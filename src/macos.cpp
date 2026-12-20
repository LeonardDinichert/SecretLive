#include "detector.hpp"
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <thread>

namespace sl
{
namespace
{
struct Attribute {
    CFTypeRef value = nullptr;
    AXError error;
    Attribute(AXUIElementRef object, CFStringRef key)
        : error(AXUIElementCopyAttributeValue(object, key, &value))
    {
    }
    ~Attribute()
    {
        if (value)
            CFRelease(value);
    }
    Attribute(const Attribute &) = delete;
    bool matches(CFStringRef expected) const { return value && CFEqual(value, expected); }
};

Focus sample(AXUIElementRef system, AXUIElementRef &sensitive)
{
    if (!AXIsProcessTrusted())
        return Focus::unknown;
    const bool secureInput = IsSecureEventInputEnabled();
    Attribute focus(system, kAXFocusedUIElementAttribute);
    if (!focus.value || CFGetTypeID(focus.value) != AXUIElementGetTypeID())
        return Focus::unknown;
    auto element = static_cast<AXUIElementRef>(focus.value);
    if (sensitive) {
        if (CFEqual(sensitive, element))
            return Focus::password;
        CFRelease(sensitive);
        sensitive = nullptr;
    }
    Attribute role(element, kAXRoleAttribute);
    if (!role.value || role.matches(kAXUnknownRole))
        return Focus::unknown;
    Attribute subrole(element, kAXSubroleAttribute);
    if (secureInput || subrole.matches(kAXSecureTextFieldSubrole) ||
        role.matches(kAXSecureTextFieldSubrole)) {
        sensitive = static_cast<AXUIElementRef>(CFRetain(element));
        return Focus::password;
    }
    if (subrole.error != kAXErrorSuccess && subrole.error != kAXErrorAttributeUnsupported &&
        subrole.error != kAXErrorNoValue)
        return Focus::unknown;
    return Focus::ordinary;
}
} // namespace

void monitor(Gate &gate, const std::atomic<bool> &stop)
{
    auto system = AXUIElementCreateSystemWide();
    if (!system)
        return;
    AXUIElementRef sensitive = nullptr;
    while (!stop.load()) {
        auto begin = now();
        Focus state = sample(system, sensitive);
        gate.report(now() - begin < lease ? state : Focus::unknown, begin);
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    if (sensitive)
        CFRelease(sensitive);
    CFRelease(system);
}
} // namespace sl
