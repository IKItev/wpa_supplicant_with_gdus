#include <iostream>
#include <string>
#include <gio/gio.h>

const gchar* WPAS_DBUS_SERVICE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_OPATH = "/fi/w1/wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACES_IFACE = "fi.w1.wpa_supplicant1.Interface";
const gchar* WPAS_DBUS_WPS_IFACE = "fi.w1.wpa_supplicant1.Interface.WPS";
const gchar* DBUS_PROPS_IFACE = "org.freedesktop.DBus.Properties";

static GMainLoop *loop = nullptr;
static GDBusConnection *sysbus = nullptr;
static GDBusProxy *iface_proxy = nullptr;
static GDBusProxy *wps_proxy = nullptr;

// 信号处理函数
static void on_signal(GDBusConnection *connection,
                     const gchar *sender_name,
                     const gchar *object_path,
                     const gchar *interface_name,
                     const gchar *signal_name,
                     GVariant *parameters,
                     gpointer user_data) {
    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)user_data;

    if (g_strcmp0(signal_name, "PropertiesChanged") == 0) {
        // 修复：根据实际信号格式解析
        GVariant *changed_properties;
        g_variant_get(parameters, "(@a{sv})", &changed_properties);

        gchar *props_str = g_variant_print(changed_properties, TRUE);
        g_print("PropertiesChanged: %s\n", props_str);
        g_free(props_str);

        // 提取 State 属性
        GVariantIter iter;
        const gchar *key;
        GVariant *value;

        g_variant_iter_init(&iter, changed_properties);
        while (g_variant_iter_next(&iter, "{&sv}", &key, &value)) {
            if (g_strcmp0(key, "State") == 0) {
                g_print("  State: %s\n", g_variant_get_string(value, nullptr));
            }
            g_variant_unref(value);
        }

        g_variant_unref(changed_properties);
    }
    else if (g_strcmp0(signal_name, "ScanDone") == 0) {
        gboolean success;
        g_variant_get(parameters, "(b)", &success);
        g_print("Scan done: success=%s\n", success ? "true" : "false");
    }
    else if (g_strcmp0(signal_name, "BSSAdded") == 0) {
        const gchar *path;
        GVariant *props;
        g_variant_get(parameters, "(o@a{sv})", &path, &props);
        g_print("BSS added: %s\n", path);
        g_variant_unref(props);
    }
    else if (g_strcmp0(signal_name, "BSSRemoved") == 0) {
        const gchar *path;
        g_variant_get(parameters, "(o)", &path);
        g_print("BSS removed: %s\n", path);
    }
    else if (g_strcmp0(signal_name, "Event") == 0) {
        const gchar *name;
        GVariant *args;
        g_variant_get(parameters, "(&s@*)", &name, &args);
        g_print("WPS event: %s\n", name);
        gchar *args_str = g_variant_print(args, TRUE);
        g_print("%s\n", args_str);
        g_free(args_str);
        g_variant_unref(args);
    }
    else if (g_strcmp0(signal_name, "Credentials") == 0) {
        GVariant *cred;
        g_variant_get(parameters, "(@a{sv})", &cred);
        gchar *cred_str = g_variant_print(cred, TRUE);
        g_print("WPS credentials: %s\n", cred_str);
        g_free(cred_str);
        g_variant_unref(cred);
    }
}

// 错误处理回调
static void on_call_finished(GObject *source_object,
                            GAsyncResult *res,
                            gpointer user_data) {
    (void)user_data;
    GError *error = nullptr;
    GVariant *result = g_dbus_proxy_call_finish(G_DBUS_PROXY(source_object), res, &error);

    if (error) {
        g_printerr("D-Bus call failed: %s\n", error->message);
        g_error_free(error);
        g_main_loop_quit(loop);
    } else {
        g_variant_unref(result);
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        g_printerr("Usage: %s <ifname>\n", argv[0]);
        return 1;
    }

    const gchar *ifname = argv[1];
    loop = g_main_loop_new(nullptr, FALSE);

    // 连接到系统总线
    GError *error = nullptr;
    sysbus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error);
    if (!sysbus) {
        g_printerr("Can't get system bus: %s\n", error->message);
        g_error_free(error);
        return 1;
    }

    // 创建wpa_supplicant代理
    GDBusProxy *wpas_proxy = g_dbus_proxy_new_sync(sysbus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_OPATH,
        WPAS_DBUS_INTERFACE,
        nullptr,
        &error);

    if (!wpas_proxy) {
        g_printerr("Can't create proxy: %s\n", error->message);
        g_error_free(error);
        return 1;
    }

    // 获取接口路径
    GVariant *if_path_var = g_dbus_proxy_call_sync(wpas_proxy,
        "GetInterface",
        g_variant_new("(s)", ifname),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (!if_path_var) {
        g_printerr("Can't get interface: %s\n", error->message);
        g_error_free(error);
        return 1;
    }

    gchar *iface_path;
    g_variant_get(if_path_var, "(o)", &iface_path);
    g_variant_unref(if_path_var);

    // 创建接口代理
    iface_proxy = g_dbus_proxy_new_sync(sysbus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        iface_path,
        WPAS_DBUS_INTERFACES_IFACE,
        nullptr,
        &error);

    if (!iface_proxy) {
        g_printerr("Can't create interface proxy: %s\n", error->message);
        g_error_free(error);
        g_free(iface_path);
        return 1;
    }

    // 创建WPS代理
    wps_proxy = g_dbus_proxy_new_sync(sysbus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        iface_path,
        WPAS_DBUS_WPS_IFACE,
        nullptr,
        &error);

    if (!wps_proxy) {
        g_printerr("Can't create WPS proxy: %s\n", error->message);
        g_error_free(error);
        g_free(iface_path);
        return 1;
    }

    // 设置ProcessCredentials属性
    GVariant *set_result = g_dbus_proxy_call_sync(
        G_DBUS_PROXY(iface_proxy),
        "org.freedesktop.DBus.Properties.Set",
        g_variant_new("(ssv)",
            WPAS_DBUS_WPS_IFACE,
            "ProcessCredentials",
            g_variant_new_boolean(TRUE)),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error);

    if (!set_result) {
        g_printerr("Can't set ProcessCredentials: %s\n", error->message);
        g_error_free(error);
    } else {
        g_variant_unref(set_result);
    }

    // 注册信号处理器
    const struct {
        const gchar *signal;
        const gchar *iface;
    } signals[] = {
        {"PropertiesChanged", WPAS_DBUS_INTERFACES_IFACE},
        {"ScanDone", WPAS_DBUS_INTERFACES_IFACE},
        {"BSSAdded", WPAS_DBUS_INTERFACES_IFACE},
        {"BSSRemoved", WPAS_DBUS_INTERFACES_IFACE},
        {"Event", WPAS_DBUS_WPS_IFACE},
        {"Credentials", WPAS_DBUS_WPS_IFACE},
        {nullptr, nullptr}
    };

    for (int i = 0; signals[i].signal; i++) {
        g_dbus_connection_signal_subscribe(sysbus,
            WPAS_DBUS_SERVICE,
            signals[i].iface,
            signals[i].signal,
            iface_path,
            nullptr,
            G_DBUS_SIGNAL_FLAGS_NONE,
            on_signal,
            nullptr,
            nullptr);
    }

    // 启动WPS
    GVariantBuilder args_builder;
    g_variant_builder_init(&args_builder, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&args_builder, "{sv}", "Role", g_variant_new_string("enrollee"));
    g_variant_builder_add(&args_builder, "{sv}", "Type", g_variant_new_string("pbc"));

    g_dbus_proxy_call(wps_proxy,
        "Start",
        g_variant_new("(a{sv})", &args_builder),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        on_call_finished,
        nullptr);

    g_print("WPS started. Press Ctrl+C to exit.\n");
    g_main_loop_run(loop);

    // 清理资源
    g_object_unref(wps_proxy);
    g_object_unref(iface_proxy);
    g_object_unref(wpas_proxy);
    g_free(iface_path);
    g_object_unref(sysbus);
    g_main_loop_unref(loop);

    return 0;
}