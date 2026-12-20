#include "detector.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <thread>

namespace sl
{
using Microsoft::WRL::ComPtr;

static Focus sample(IUIAutomation *automation, ComPtr<IUIAutomationElement> &sensitive)
{
    ComPtr<IUIAutomationElement> element;
    if (FAILED(automation->GetFocusedElement(&element)) || !element)
        return Focus::unknown;
    BOOL secure = FALSE;
    if (FAILED(element->get_CurrentIsPassword(&secure)))
        return Focus::unknown;
    if (secure) {
        sensitive = element;
        return Focus::password;
    }
    if (sensitive) {
        BOOL same = FALSE;
        if (FAILED(automation->CompareElements(sensitive.Get(), element.Get(), &same)))
            return Focus::unknown;
        if (same)
            return Focus::password;
        sensitive.Reset();
    }
    return Focus::ordinary;
}

void monitor(Gate &gate, const std::atomic<bool> &stop)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        return;
    {
        ComPtr<IUIAutomation> automation;
        ComPtr<IUIAutomationElement> sensitive;
        if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&automation)))) {
            ComPtr<IUIAutomation2> limits;
            if (SUCCEEDED(automation.As(&limits))) {
                limits->put_ConnectionTimeout(500);
                limits->put_TransactionTimeout(500);
            }
            while (!stop.load()) {
                const auto begin = now();
                auto state = sample(automation.Get(), sensitive);
                gate.report(now() - begin < lease ? state : Focus::unknown, begin);
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
        }
    }
    CoUninitialize();
}
} // namespace sl
