#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <malloc.h>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// --- 1. antlr4-thresher (.rodata compile-time tables) ---
#include "parse/G4Reader.h"
#include "primeval/LexerGenerator.h"
#include "primeval/LexerStream.h"
#include "primeval/ParserGenerator.h"
#include "primeval/ParserStream.h"

// --- 2. Official antlr4-cpp-runtime ---
#include <antlr4-runtime.h>
#include "XPath31Lexer.h"
#include "XPath31Parser.h"

static constexpr char8_t g4LexerBuf[] = {
    #embed "XPath31Lexer.g4"
};
static constexpr char8_t g4ParserBuf[] = {
    #embed "XPath31Parser.g4"
};
static constexpr char8_t expressionsBuf[] = {
    #embed "expressions.txt"
};

static constexpr auto lexerAST  = sylvanmats::antlr4::parse::G4Reader::bake(g4LexerBuf);
static constexpr auto parserAST = sylvanmats::antlr4::parse::G4Reader::bake(g4ParserBuf);

static constexpr auto compiledLexer =
    sylvanmats::primeval::LexerGenerator<>::generate(g4LexerBuf, lexerAST);
static constexpr auto compiledParser =
    sylvanmats::primeval::ParserGenerator<>::generate(
        g4ParserBuf, parserAST, g4LexerBuf, compiledLexer
    );

constexpr std::u8string_view lexerSrc{g4LexerBuf, sizeof(g4LexerBuf)};
constexpr std::u8string_view parserSrc{g4ParserBuf, sizeof(g4ParserBuf)};
static constexpr uint16_t RULE_XPATH = compiledParser.rule_id<"xpath">(parserSrc);

struct BenchResult {
    std::string label;
    size_t passed{0};
    size_t total{0};
    double cold_first_ms{0.0};
    double warm_median_ms{0.0};
    size_t heap_bytes_delta{0};
};

template <typename T>
inline void do_not_optimize(const T& val) {
    asm volatile("" : : "r,m"(val) : "memory");
}

struct NoopVisitor {
    template <typename Tok>
    constexpr void on_enter_rule(uint16_t, const Tok&) noexcept {}
    template <typename Tok>
    constexpr void on_token(const Tok&) noexcept {}
    template <typename Tok>
    constexpr void on_exit_rule(uint16_t, const Tok&) noexcept {}
};

BenchResult run_thresher_bench(
    std::string label,
    std::span<const std::u8string_view> lines,
    bool build_ast
) {
    BenchResult res{.label = std::move(label), .total = lines.size()};

    auto run_once = [&](size_t& ok_count) -> double {
        ok_count = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (std::u8string_view line : lines) {
            sylvanmats::primeval::LexerStream lex(compiledLexer, lexerSrc, line);
            sylvanmats::primeval::ParserStream parser(compiledParser, lex);
            bool ok = false;
            if (build_ast) {
                auto ast = parser.parse_ast(RULE_XPATH, ok);
                do_not_optimize(std::get<0>(ast).size());
            } else {
                NoopVisitor vis{};
                ok = parser.parse(RULE_XPATH, vis);
                do_not_optimize(ok);
            }
            if (ok) ++ok_count;
        }
        auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double, std::milli>(t1 - t0).count();
    };

    struct mallinfo2 mi0 = mallinfo2();
    res.cold_first_ms = run_once(res.passed);
    struct mallinfo2 mi1 = mallinfo2();
    res.heap_bytes_delta = (mi1.uordblks > mi0.uordblks) ? (mi1.uordblks - mi0.uordblks) : 0;

    std::vector<double> samples(7);
    for (double& s : samples) {
        size_t tmp = 0;
        s = run_once(tmp);
    }
    std::sort(samples.begin(), samples.end());
    res.warm_median_ms = samples[samples.size() / 2];
    return res;
}

BenchResult run_antlr4_bench(
    std::string label,
    std::span<const std::string_view> lines,
    antlr4::atn::PredictionMode mode
) {
    BenchResult res{.label = std::move(label), .total = lines.size()};

    auto run_once = [&](size_t& ok_count) -> double {
        ok_count = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (std::string_view line : lines) {
        try {
            antlr4::ANTLRInputStream input(line);
            gen::XPath31Lexer lexer(&input);
            lexer.removeErrorListeners();
            antlr4::CommonTokenStream tokens(&lexer);
            gen::XPath31Parser parser(&tokens);
            parser.removeErrorListeners();
            parser.getInterpreter<antlr4::atn::ParserATNSimulator>()->setPredictionMode(mode);

            auto* tree = parser.xpath();
            do_not_optimize(tree);
            if (parser.getNumberOfSyntaxErrors() == 0) {
                ++ok_count;
            }
        } catch (const std::exception&) {
            // Count non-UTF-8 or runtime exceptions as failed parses
        }
        }
        auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double, std::milli>(t1 - t0).count();
    };

    struct mallinfo2 mi0 = mallinfo2();
    res.cold_first_ms = run_once(res.passed);
    struct mallinfo2 mi1 = mallinfo2();
    res.heap_bytes_delta = (mi1.uordblks > mi0.uordblks) ? (mi1.uordblks - mi0.uordblks) : 0;

    std::vector<double> samples(7);
    for (double& s : samples) {
        size_t tmp = 0;
        s = run_once(tmp);
    }
    std::sort(samples.begin(), samples.end());
    res.warm_median_ms = samples[samples.size() / 2];
    return res;
}

void print_row(const BenchResult& r) {
    double us_per_expr = (r.warm_median_ms * 1000.0) / static_cast<double>(r.total);
    double exprs_per_sec = (static_cast<double>(r.total) * 1000.0) / r.warm_median_ms;
    std::cout << std::left << std::setw(36) << r.label
              << " | " << std::right << std::setw(4) << r.passed << "/" << r.total
              << " | " << std::setw(9) << std::fixed << std::setprecision(2) << r.cold_first_ms << " ms"
              << " | " << std::setw(9) << std::fixed << std::setprecision(2) << r.warm_median_ms << " ms"
              << " | " << std::setw(8) << std::fixed << std::setprecision(1) << us_per_expr << " us"
              << " | " << std::setw(9) << std::fixed << std::setprecision(0) << exprs_per_sec << "/s"
              << " | " << std::setw(9) << r.heap_bytes_delta << " B\n";
}

int main() {
    constexpr std::u8string_view allLinesRaw{expressionsBuf, sizeof(expressionsBuf)};
    std::u8string_view allLines = allLinesRaw;
    if (allLines.size() >= 3 &&
        allLines[0] == u8'\xEF' && allLines[1] == u8'\xBB' && allLines[2] == u8'\xBF') {
        allLines.remove_prefix(3);
    }
    std::vector<std::u8string_view> u8_lines;
    std::vector<std::string_view> sv_lines;

    for (auto line_range : allLines | std::views::split(u8'\n')) {
        std::u8string_view line(line_range.begin(), line_range.end());
        if (!line.empty() && line.back() == u8'\r') line.remove_suffix(1);
        while (!line.empty() && (line.back() == u8' ' || line.back() == u8'\t')) line.remove_suffix(1);
        if (!line.empty() && line.back() == u8';') line.remove_suffix(1);
        if (line.empty()) continue;

        u8_lines.push_back(line);
        sv_lines.emplace_back(reinterpret_cast<const char*>(line.data()), line.size());
    }

    auto r_antlr_ll  = run_antlr4_bench("antlr4-cpp-runtime (LL)", sv_lines, antlr4::atn::PredictionMode::LL);
    auto r_antlr_sll = run_antlr4_bench("antlr4-cpp-runtime (SLL)", sv_lines, antlr4::atn::PredictionMode::SLL);
    auto r_thr_rec   = run_thresher_bench("antlr4-thresher (Visitor/Recognize)", u8_lines, false);
    auto r_thr_ast   = run_thresher_bench("antlr4-thresher (Collapsed AST)", u8_lines, true);

    std::cout << std::left << std::setw(36) << "Engine"
              << " | Pass      | Cold+1st     | Warm Median  | Latency     | Throughput   | Heap Delta\n"
              << std::string(115, '-') << "\n";
    print_row(r_antlr_ll);
    print_row(r_antlr_sll);
    print_row(r_thr_rec);
    print_row(r_thr_ast);
    return 0;
}
