#include "detector.hpp"
#include <gio/gio.h>
#include <atspi/atspi-constants.h>
#include <memory>
#include <string>
#include <thread>

namespace sl
{
namespace
{
using Variant = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;
using Bus = std::unique_ptr<GDBusConnection, decltype(&g_object_unref)>;
constexpr auto accessible = "org.a11y.atspi.Accessible";
constexpr auto registry = "org.a11y.atspi.Registry";

Variant call(GDBusConnection *bus, const char *name, const char *path, const char *iface,
             const char *method, GVariant *args, const char *reply)
{
    return Variant(g_dbus_connection_call_sync(bus, name, path, iface, method, args, G_VARIANT_TYPE(reply),
                                               G_DBUS_CALL_FLAGS_NONE, 100, nullptr, nullptr),
                   g_variant_unref);
}

struct Target {
    Gate &gate;
    std::string owner, path;
    bool sensitive = false;

    Focus sample(GDBusConnection *bus)
    {
        if (owner.empty())
            return Focus::unknown;
        auto states = call(bus, owner.c_str(), path.c_str(), accessible, "GetState", nullptr, "(au)");
        if (!states)
            return Focus::unknown;
        Variant words(g_variant_get_child_value(states.get(), 0), g_variant_unref);
        if (!g_variant_n_children(words.get()))
            return Focus::unknown;
        guint32 mask = 0;
        g_variant_get_child(words.get(), 0, "u", &mask);
        if (!(mask & (1u << ATSPI_STATE_FOCUSED)))
            return Focus::unknown;
        if (sensitive)
            return Focus::password;
        auto role = call(bus, owner.c_str(), path.c_str(), accessible, "GetRole", nullptr, "(u)");
        if (!role)
            return Focus::unknown;
        guint32 value = 0;
        g_variant_get(role.get(), "(u)", &value);
        if (value == ATSPI_ROLE_INVALID || value == ATSPI_ROLE_UNKNOWN)
            return Focus::unknown;
        sensitive = value == ATSPI_ROLE_PASSWORD_TEXT;
        return sensitive ? Focus::password : Focus::ordinary;
    }
};

void changed(GDBusConnection *, const gchar *sender, const gchar *path, const gchar *, const gchar *,
             GVariant *args, gpointer user)
{
    auto &target = *static_cast<Target *>(user);
    if (!sender || !path || g_variant_n_children(args) < 2)
        return;
    Variant detail(g_variant_get_child_value(args, 1), g_variant_unref);
    if (!g_variant_is_of_type(detail.get(), G_VARIANT_TYPE_INT32))
        return;
    if (g_variant_get_int32(detail.get())) {
        if (target.owner != sender || target.path != path)
            target.sensitive = false;
        target.owner = sender;
        target.path = path;
    } else if (target.owner == sender && target.path == path) {
        target.owner.clear();
        target.path.clear();
        target.gate.report(Focus::unknown, now());
    }
}

// Use a private accessibility connection. Do not replace the host's GLib
// context or subscribe to keyboard, text-change or value-change events.
void session(GMainContext *context, Gate &gate, const std::atomic<bool> &stop)
{
    Bus sessionBus(g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr), g_object_unref);
    if (!sessionBus)
        return;
    auto reply = call(sessionBus.get(), "org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress",
                      nullptr, "(s)");
    if (!reply)
        return;
    const char *address;
    g_variant_get(reply.get(), "(&s)", &address);
    auto flags = GDBusConnectionFlags(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                      G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION);
    Bus bus(g_dbus_connection_new_for_address_sync(address, flags, nullptr, nullptr, nullptr),
            g_object_unref);
    if (!bus)
        return;
    g_dbus_connection_set_exit_on_close(bus.get(), FALSE);
    Target target{gate, {}, {}, false};
    auto id = g_dbus_connection_signal_subscribe(bus.get(), nullptr, "org.a11y.atspi.Event.Object",
                                                 "StateChanged", nullptr, "focused",
                                                 G_DBUS_SIGNAL_FLAGS_NONE, changed, &target, nullptr);
    auto registered = call(
        bus.get(), registry, "/org/a11y/atspi/registry", registry, "RegisterEvent",
        g_variant_new("(s@ass)", "object:state-changed:focused", g_variant_new_strv(nullptr, 0), ""), "()");
    while (registered && !stop.load() && !g_dbus_connection_is_closed(bus.get())) {
        for (int i = 0; i < 64 && g_main_context_iteration(context, FALSE); ++i) {
        }
        const auto begin = now();
        auto state = target.sample(bus.get());
        gate.report(now() - begin < lease ? state : Focus::unknown, begin);
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    g_dbus_connection_signal_unsubscribe(bus.get(), id);
    g_dbus_connection_close_sync(bus.get(), nullptr, nullptr);
}
} // namespace

void monitor(Gate &gate, const std::atomic<bool> &stop)
{
    auto *context = g_main_context_new();
    g_main_context_push_thread_default(context);
    while (!stop.load()) {
        session(context, gate, stop);
        gate.report(Focus::unknown, now());
        for (int i = 0; i < 20 && !stop.load(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    g_main_context_pop_thread_default(context);
    g_main_context_unref(context);
}
} // namespace sl
