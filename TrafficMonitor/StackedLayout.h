#pragma once

#include "PdhHardwareQuery/GpuReadings.h"
#include <cwchar>

namespace stacked
{
    struct Column
    {
        int x, width;
    };

    struct Layout
    {
        Column network, system, graphics, disk;
        std::array<std::wstring, 2> labels;
    };

    // Keep the normal rate string whenever it fits. Only extreme rates need
    // reduced precision or larger units to fit beside the other columns.
    inline std::wstring CompactRate(uint64_t bytesPerSecond)
    {
        constexpr wchar_t units[] = L"KMGTPE";
        double rate = static_cast<double>(bytesPerSecond) / 1024;
        size_t index = 0;
        while (rate >= 999.95 && index < 5)
        {
            rate /= 1024;
            ++index;
        }
        wchar_t buffer[24]{};
        std::swprintf(buffer, 24, L"%.1f%lcB/s", rate, units[index]);
        return buffer;
    }

    // Keep the original six-item window. Reserve the maximum percentages
    // before choosing labels so changing a value never moves another column.
    template<class Measure>
    Layout Fit(int width, const gpu::Readings& cards, Measure measure)
    {
        const int space = measure(L" ");
        const int pct = measure(L"100%");
        const int disk = (std::max)(pct, measure(L"DISK"));
        const int system = (std::max)(measure(L"RAM:"), measure(L"CPU:")) + pct;
        const int network = (std::max)(measure(L"\x2191:"), measure(L"\x2193:")) + measure(L"88.88 MB/s");
        Layout result{};
        for (size_t i = 0; i < 2; ++i)
            result.labels[i] = cards[i].label + L":";
        int label = (std::max)(measure(result.labels[0].c_str()), measure(result.labels[1].c_str()));
        int remaining = width - disk - system - network - label - pct;
        if (remaining < 2 * space)
        {
            result.labels = { L"G1:", L"G2:" };
            label = measure(L"G1:");
            remaining = width - disk - system - network - label - pct;
        }
        // Two margins, three double-width gutters and three label gaps.
        const int margin = (std::max)(1, remaining / 11);
        const int gutter = 2 * margin;
        const int inner = (std::max)(1, (std::min)(space, (remaining - 8 * margin + 1) / 3));
        const int systemX = margin + network + inner + gutter;
        const int gpuX = systemX + system + inner + gutter;
        const int diskX = width - margin - disk;
        result.network = { margin, network + inner };
        result.system = { systemX, system + inner };
        result.graphics = { gpuX, diskX - gutter - gpuX };
        result.disk = { diskX, disk };
        return result;
    }
}
