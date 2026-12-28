#include "stdafx.h"
#include "GpuUsage.h"

///////////////////////////////////////////////////////////////////////////////////////////
// CPdhGPUUsage 实现
///////////////////////////////////////////////////////////////////////////////////////////
CPdhGPUUsage::CPdhGPUUsage()
: CPdhQuery(_T("\\GPU Engine(*)\\Utilization Percentage"))
{
}

bool CPdhGPUUsage::RefreshAdapters()
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        return false;

    ComPtr<IDXGIFactory6> ordered;
    factory.As(&ordered);
    gpu::Readings adapters;
    std::map<std::wstring, unsigned> occurrences;
    for (UINT i = 0; ; ++i)
    {
        ComPtr<IDXGIAdapter1> adapter;
        // Prefer integrated, discrete, then external GPUs, independent of
        // which monitor is primary. Older Windows builds use DXGI order.
        HRESULT hr = ordered
            ? ordered->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_MINIMUM_POWER,
                IID_PPV_ARGS(&adapter))
            : factory->EnumAdapters1(i, &adapter);
        if (hr == DXGI_ERROR_NOT_FOUND)
            break;
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(hr) || !adapter || FAILED(adapter->GetDesc1(&desc)))
            return false;
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
            continue;

        gpu::Reading card;
        card.luid = (static_cast<uint64_t>(desc.AdapterLuid.HighPart) << 32) | desc.AdapterLuid.LowPart;
        card.name = desc.Description[0] ? desc.Description : L"Graphics adapter";
        card.label = gpu::ShortLabel(desc.VendorId, card.name);
        wchar_t model[40]{};
        swprintf_s(model, L"%08X-%08X-%08X-%08X", desc.VendorId, desc.DeviceId, desc.SubSysId, desc.Revision);
        card.key = std::wstring(model) + L"-" + std::to_wstring(++occurrences[model]);
        adapters.push_back(std::move(card));
    }
    m_factory = std::move(factory);
    m_adapters = std::move(adapters);
    return true;
}

int CPdhGPUUsage::Sample(gpu::Readings& cards)
{
    const auto now = GetTickCount64();
    if (now >= m_retry_after && (!m_factory || !m_factory->IsCurrent()))
    {
        if (!RefreshAdapters())
            m_retry_after = now + 5000;
    }
    cards = m_adapters;
    if (!isInitialized && now >= m_query_retry_after && !Initialize())
        m_query_retry_after = now + 15000;

    std::vector<CounterValueItem> values;
    if (cards.empty() || !QueryValues(values))
        return -1;

    gpu::EngineTotals totals;
    for (const auto& item : values)
        totals.Add(item.name, item.value);
    return totals.Apply(cards);
}
