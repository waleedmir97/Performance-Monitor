#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace gpu
{
    struct Reading
    {
        uint64_t luid{};
        std::wstring key;    // Hardware and occurrence, independent of the per-boot LUID.
        std::wstring name;
        std::wstring label;
        int percent{ -1 };
    };

    using Readings = std::vector<Reading>;
    using Selection = std::array<std::wstring, 2>;

    inline std::wstring ShortLabel(uint32_t vendor, const std::wstring& name)
    {
        if (vendor == 0x8086)
            return name.find(L"Arc") != std::wstring::npos ? L"Arc" : L"Intel";
        if (vendor == 0x10de)
        {
            if (name.find(L"RTX") != std::wstring::npos) return L"RTX";
            if (name.find(L"GTX") != std::wstring::npos) return L"GTX";
            return L"NV";
        }
        if (vendor == 0x1002)
            return name.find(L"RX") != std::wstring::npos ? L"RX" : L"AMD";
        return {};
    }

    // Preserve the two slots when activity changes. A saved pair only applies
    // if both adapters are present, e.g. after an eGPU is reconnected.
    inline void SelectForDisplay(Readings& cards, const Selection& preferred)
    {
        if (cards.size() < 2)
            return;
        if (cards.size() > 2 && !preferred[0].empty() && !preferred[1].empty())
        {
            const auto find = [&](const std::wstring& key) {
                return std::find_if(cards.begin(), cards.end(),
                    [&](const Reading& card) { return card.key == key; });
            };
            auto first = find(preferred[0]);
            auto second = find(preferred[1]);
            if (first != cards.end() && second != cards.end() && first != second)
            {
                std::iter_swap(cards.begin(), first);
                std::iter_swap(cards.begin() + 1, find(preferred[1]));
            }
        }
        if (cards[0].label == cards[1].label)
        {
            cards[0].label = L"G1";
            cards[1].label = L"G2";
        }
        if (cards[0].label.empty()) cards[0].label = L"G1";
        if (cards[1].label.empty()) cards[1].label = L"G2";
    }

    // Parse only numeric identity. Some drivers provide an empty engine type
    // and multiple independent engines can have the same type.
    using Engine = std::tuple<uint64_t, uint32_t, uint32_t>;
    inline bool ParseEngine(std::wstring_view name, Engine& engine)
    {
        const auto start = name.find(L"luid_");
        if (start == std::wstring_view::npos)
            return false;
        name.remove_prefix(start);
        const auto field = [&](std::wstring_view prefix, unsigned base, uint32_t& result) {
            if (!name.starts_with(prefix))
                return false;
            name.remove_prefix(prefix.size());
            if (base == 16 && (name.starts_with(L"0x") || name.starts_with(L"0X")))
                name.remove_prefix(2);
            uint64_t value = 0;
            size_t i = 0;
            while (i < name.size() && name[i] != L'_')
            {
                const wchar_t ch = name[i++];
                unsigned digit;
                if (ch >= L'0' && ch <= L'9') digit = ch - L'0';
                else if (ch >= L'a' && ch <= L'f') digit = ch - L'a' + 10;
                else if (ch >= L'A' && ch <= L'F') digit = ch - L'A' + 10;
                else return false;
                value = value * base + digit;
                if (digit >= base || value > UINT32_MAX)
                    return false;
            }
            name.remove_prefix(i);
            result = static_cast<uint32_t>(value);
            return i != 0;
        };
        uint32_t high, low, physical, index;
        if (!field(L"luid_", 16, high) || !field(L"_", 16, low) ||
            !field(L"_phys_", 10, physical) || !field(L"_eng_", 10, index))
            return false;
        engine = { (uint64_t{high} << 32) | low, physical, index };
        return true;
    }

    class EngineTotals
    {
    public:
        void Add(std::wstring_view name, double percent)
        {
            Engine key;
            if (std::isfinite(percent) && percent >= 0 && ParseEngine(name, key))
                m_totals[key] += percent;
        }

        int Apply(Readings& cards) const
        {
            int overall = -1;
            for (auto& card : cards)
            {
                card.percent = -1;
                auto it = m_totals.lower_bound(Engine{ card.luid, 0, 0 });
                for (; it != m_totals.end() && std::get<0>(it->first) == card.luid; ++it)
                {
                    const int value = static_cast<int>((std::min)(100., it->second) + 0.5);
                    card.percent = (std::max)(card.percent, value);
                }
                overall = (std::max)(overall, card.percent);
            }
            return overall;
        }

    private:
        std::map<Engine, double> m_totals;
    };
}
