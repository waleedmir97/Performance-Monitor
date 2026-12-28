// Run from a VS x64 Developer shell: cl /std:c++20 /EHsc /W4 tests\StackedGpuTests.cpp user32.lib gdi32.lib
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <cwchar>
#include "../TrafficMonitor/StackedLayout.h"

static void CheckReadings()
{
    gpu::Readings pair{
        { 0x100000001ULL, L"a", L"Intel Iris Xe", L"Intel" },
        { 0x200000001ULL, L"b", L"NVIDIA GeForce RTX", L"RTX" }
    };
    gpu::EngineTotals totals;
    assert(totals.Apply(pair) == -1);
    totals.Add(L"pid_1_luid_0x00000001_0x00000001_phys_0_eng_12_engtype_", 20.3);
    totals.Add(L"pid_2_luid_0x00000001_0x00000001_phys_0_eng_12_engtype_", 15.4);
    totals.Add(L"pid_3_luid_0x00000001_0x00000001_phys_1_eng_12_engtype_", 8.0);
    totals.Add(L"pid_1_luid_0x00000001_0x00000001_phys_0_eng_11_engtype_", 28.2);
    totals.Add(L"pid_1_luid_0x00000003_0x00000001_phys_0_eng_0_engtype_3D", 100);
    totals.Add(L"bad_name", 90);
    totals.Add(L"pid_5_luid_0x100000001_0x00000001_phys_0_eng_0_engtype_3D", 99);
    totals.Add(L"pid_5_luid_0x1_0x1_phys_0_eng_A", 92);
    assert(totals.Apply(pair) == 36);
    assert(pair[0].percent == 36 && pair[1].percent == -1);
    totals.Add(L"pid_1_luid_0x2_0x1_phys_0_eng_1_engtype_Copy", 0.);
    assert(totals.Apply(pair) == 36 && pair[1].percent == 0);
    totals.Add(L"pid_1_luid_0x2_0x1_phys_0_eng_3_engtype_Copy", 78.5);
    totals.Add(L"pid_1_luid_0x2_0x1_phys_0_eng_4_engtype_Copy", 31.0);
    assert(totals.Apply(pair) == 79 && pair[1].percent == 79 && pair[0].percent == 36);
    totals.Add(L"pid_2_luid_0x2_0x1_phys_0_eng_3_engtype_Copy", 32.);
    assert(totals.Apply(pair) == 100 && pair[1].percent == 100);
    assert(gpu::EngineTotals{}.Apply(pair) == -1);
    assert(pair[0].percent == -1 && pair[1].percent == -1);
    assert(gpu::ShortLabel(0x8086, L"Intel(R) Iris(R) Xe Graphics") == L"Intel");
    assert(gpu::ShortLabel(0x8086, L"Intel(R) Arc(TM)") == L"Arc");
    assert(gpu::ShortLabel(0x10de, L"NVIDIA GeForce RTX 3050 Ti Laptop GPU") == L"RTX");
    assert(gpu::ShortLabel(0x1002, L"AMD Radeon RX 7900") == L"RX");
    assert(stacked::CompactRate(157286400) == L"150.0MB/s");
    assert(stacked::CompactRate(1000ULL << 20) == L"1.0GB/s");
    assert(stacked::CompactRate(2048ULL << 30) == L"2.0TB/s");
    assert(stacked::CompactRate(UINT64_MAX) == L"16.0EB/s");

    auto three = pair;
    three.push_back({ 0x300000001ULL, L"c", L"NVIDIA GeForce RTX", L"RTX" });
    auto saved = three;
    gpu::SelectForDisplay(saved, {L"c", L"b"});
    assert(saved[0].key == L"c" && saved[1].key == L"b" && saved[2].key == L"a");
    assert(saved[0].label == L"G1" && saved[1].label == L"G2");
    gpu::SelectForDisplay(three, {L"b", L"a"});
    assert(three[0].key == L"b" && three[1].key == L"a");
    gpu::SelectForDisplay(pair, {L"c", L"b"});
    assert(pair[0].key == L"a" && pair[1].key == L"b");
    pair[0].label = gpu::ShortLabel(0xffff, L"Unknown");
    gpu::SelectForDisplay(pair, {});
    assert(pair[0].label == L"G1" && pair[1].label == L"RTX");
    pair.resize(1);
    gpu::SelectForDisplay(pair, {});
    assert(pair.size() == 1);
}

static void CheckWidths(int dpi)
{
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    auto previous = SelectObject(dc, font);
    const auto measure = [dc](const wchar_t* text) {
        SIZE size{};
        const BOOL ok = GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &size);
        assert(ok);
        return static_cast<int>(size.cx);
    };
    const int width = (std::max)(measure(L"\x2191: "), measure(L"\x2193: ")) + measure(L"8888.8MB/s ") +
        (std::max)(measure(L"CPU: "), measure(L"GPU: ")) + (std::max)(measure(L"RAM: "), measure(L"DISK: ")) +
        2 * measure(L"100 %") + 4 * (8 * dpi / 96);
    const int pct = measure(L"100%");
    for (const auto* label : {L"Intel", L"RTX", L"AMD", L"Arc", L"RX", L"GTX", L"G1", L"Unusually long name"})
    {
        gpu::Readings cards(2);
        cards[0].label = label;
        cards[1].label = L"RTX";
        gpu::SelectForDisplay(cards, {});
        auto layout = stacked::Fit(width, cards, measure);
        const auto& [net, sys, gpu, disk, tags] = layout;
        assert(net.x >= 0 && net.x + net.width < sys.x && sys.x + sys.width < gpu.x);
        assert(gpu.x + gpu.width < disk.x && disk.x + disk.width <= width);
        assert(disk.width >= pct && disk.width >= measure(L"DISK"));
        assert(sys.width > measure(L"RAM:") + pct && sys.width > measure(L"CPU:") + pct);
        for (const auto& tag : tags)
            assert(gpu.width > measure(tag.c_str()) + pct);
        assert(net.width > measure(L"\x2191:") + measure(L"88.88 MB/s"));
        for (const auto rate : { 999ULL << 10, 999ULL << 20, 999ULL << 30, 999ULL << 40,
                                 999ULL << 50, 0xffffffffffffffffULL })
            assert(net.width > measure(L"\x2191") + measure(stacked::CompactRate(rate).c_str()));
        if (wcscmp(label, L"Intel") == 0)
        {
            std::wprintf(L"%d dpi, %d x %d, %ls %ls, columns %d %d %d %d\n",
                dpi, width, 32 * dpi / 96, tags[0].c_str(), tags[1].c_str(),
                net.width, sys.width, gpu.width, disk.width);
            assert(tags[0] == L"Intel:" && tags[1] == L"RTX:");
        }
    }
    SelectObject(dc, previous);
    DeleteObject(font);
    DeleteDC(dc);
}

int main()
{
    CheckReadings();
    for (const int dpi : {96, 120, 144, 168, 192, 216, 240, 264, 288, 336, 384})
        CheckWidths(dpi);
    std::wprintf(L"GPU and layout checks passed.\n");
}
