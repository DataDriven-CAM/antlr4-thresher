#pragma once
#include <string>
#include <string_view>
#include <sstream>
#include <vector>
#include <span>
#include <tuple>
#include <concepts>
#include <meta>
#include <variant>
#include <format>
#include <iostream>
#include <functional>
#include <ranges>

#include "metaphrase/CairnMarker.h"

namespace sylvanmats::metaphrase::g4{

    template<typename Type, size_t BufferSize>
    class GBackusNaurFormation{
        private:
        static constexpr size_t MaxNodes = std::max(size_t{128}, BufferSize / 6);
        static constexpr size_t TotalRuleSlots = MaxNodes * 3;
        static constexpr size_t AccumulatorSize = std::max(size_t{16384}, BufferSize * 4);
        public:
        GBackusNaurFormation() = default;
        GBackusNaurFormation(const GBackusNaurFormation& orig) = delete;
        GBackusNaurFormation(GBackusNaurFormation&& orig) = delete;
        GBackusNaurFormation& operator=(const GBackusNaurFormation& orig) = delete;
        GBackusNaurFormation& operator=(GBackusNaurFormation&& orig) = delete;
        ~GBackusNaurFormation() = default;
        constexpr cairns::fixed_string<AccumulatorSize> operator ()(const Type& ve){
            
            cairns::fixed_accumulator<AccumulatorSize> g4Acc{};
            g4Acc.append("# --- METAPHRASED LLAMA COMPATIBLE GBNF GRAMMAR ---\n");
            g4Acc.append("# Generated automatically from source Antlrv4 g4 definitions\n\n");
            return cairns::fixed_string<AccumulatorSize>(g4Acc.data(), g4Acc.size());
        }
    };

}