#pragma once
#include "PdhQuery.h"
#include "GpuReadings.h"
#include <dxgi1_6.h>
#include <wrl/client.h>

// GPU利用率监控类
class CPdhGPUUsage : public CPdhQuery
{
public:
    CPdhGPUUsage();
    int Sample(gpu::Readings& cards);

private:
    bool RefreshAdapters();
    Microsoft::WRL::ComPtr<IDXGIFactory1> m_factory;
    gpu::Readings m_adapters;
    ULONGLONG m_retry_after{};
    ULONGLONG m_query_retry_after{};
};
