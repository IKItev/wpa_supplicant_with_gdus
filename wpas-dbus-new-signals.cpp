#include <glib.h>
#include <gio/gio.h>
#include <iostream>
#include <iomanip>
#include <vector>
#include <cctype>
#include <cstdlib>
#include <algorithm>
#include <list>

// D-Bus 常量定义
const gchar* WPAS_DBUS_SERVICE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_OPATH = "/fi/w1/wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACES_INTERFACE = "fi.w1.wpa_supplicant1.Interface";
const gchar* WPAS_DBUS_BSS_INTERFACE = "fi.w1.wpa_supplicant1.BSS";
const gchar* WPAS_DBUS_NETWORK_INTERFACE = "fi.w1.wpa_supplicant1.Network";
const gchar* DBUS_PROPERTIES_INTERFACE = "org.freedesktop.DBus.Properties";

// 全局变量
GDBusConnection* bus_connection = nullptr;
GDBusProxy* global_proxy = nullptr;
GMainLoop* main_loop = nullptr;

std::list<guint> signal_subscriptions;

// 将字节数组转换为可打印字符串
std::string byte_array_to_string(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_BYTESTRING)) {
        return "";
    }

    gsize size;
    const guint8* data = static_cast<const guint8*>(g_variant_get_data(var));
    size = g_variant_get_size(var);

    std::string result;
    for (gsize i = 0; i < size; i++) {
        if (data[i] >= 32 && data[i] < 127) {
            result += static_cast<char>(data[i]);
        } else {
            char buf[5];
            snprintf(buf, sizeof(buf), "%%%02X", data[i]);
            result += buf;
        }
    }
    return result;
}

// 将字节数组转换为十六进制字符串
std::string byte_array_to_hex(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_BYTESTRING)) {
        return "";
    }

    gsize size;
    const guint8* data = static_cast<const guint8*>(g_variant_get_data(var));
    size = g_variant_get_size(var);

    std::string result;
    for (gsize i = 0; i < size; i++) {
        char buf[3];
        snprintf(buf, sizeof(buf), "%02X", data[i]);
        result += buf;
        if (i < size - 1) result += ":";
    }
    return result;
}

// 添加取消所有信号订阅的函数
void unsubscribe_all_signals() {
    for (guint id : signal_subscriptions) {
        g_dbus_connection_signal_unsubscribe(bus_connection, id);
    }
    signal_subscriptions.clear();
}

// 修改信号订阅函数，保存订阅ID
guint subscribe_signal(const gchar* sender,
                       const gchar* interface_name,
                       const gchar* member,
                       const gchar* object_path,
                       const gchar* arg0,
                       GDBusSignalFlags flags,
                       GDBusSignalCallback callback) {
    guint id = g_dbus_connection_signal_subscribe(
        bus_connection,
        sender,
        interface_name,
        member,
        object_path,
        arg0,
        flags,
        callback,
        nullptr,
        nullptr
    );
    if (id > 0) {
        signal_subscriptions.push_back(id);
    }
    return id;
}

// 列出所有接口
void list_interfaces() {
    if (!global_proxy) return;

    GVariant* ifaces = g_dbus_proxy_get_cached_property(global_proxy, "Interfaces");
    if (!ifaces) return;

    if (!g_variant_is_of_type(ifaces, G_VARIANT_TYPE("ao"))) {
        g_variant_unref(ifaces);
        return;
    }

    GVariantIter iter;
    g_variant_iter_init(&iter, ifaces);
    gchar* path;
    while (g_variant_iter_next(&iter, "o", &path)) {
        GError* error = nullptr;
        GDBusProxy* iface_proxy = g_dbus_proxy_new_sync(
            bus_connection,
            G_DBUS_PROXY_FLAGS_NONE,
            nullptr,
            WPAS_DBUS_SERVICE,
            path,
            WPAS_DBUS_INTERFACES_INTERFACE,
            nullptr,
            &error
        );
    
        if (iface_proxy) {
            GVariant* ifname = g_dbus_proxy_get_cached_property(iface_proxy, "Ifname");
            if (ifname && g_variant_is_of_type(ifname, G_VARIANT_TYPE_STRING)) {
                std::cout << g_variant_get_string(ifname, nullptr) << std::endl;
            }
            if (ifname) g_variant_unref(ifname);
            g_object_unref(iface_proxy);
        }
    
        if (error) {
            std::cerr << "Error: " << error->message << std::endl;
            g_error_free(error);
        }
    
        g_free(path);
    }

    g_variant_unref(ifaces);
}

// 显示BSS信息
void show_bss(const gchar* bss_path) {
    GError* error = nullptr;
    GDBusProxy* bss_proxy = g_dbus_proxy_new_sync(
        bus_connection,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        bss_path,
        WPAS_DBUS_BSS_INTERFACE,
        nullptr,
        &error
    );

    if (!bss_proxy) {
        if (error) {
            std::cerr << "Failed to create BSS proxy: " << error->message << std::endl;
            g_error_free(error);
        }
        return;
    }

    // 使用局部变量管理属性
    GVariant* bssid_var = nullptr;
    GVariant* ssid_var = nullptr;
    GVariant* wpa_var = nullptr;
    GVariant* rsn_var = nullptr;
    GVariant* freq_var = nullptr;
    GVariant* signal_var = nullptr;
    GVariant* rates_var = nullptr;

    bssid_var = g_dbus_proxy_get_cached_property(bss_proxy, "BSSID");
    ssid_var = g_dbus_proxy_get_cached_property(bss_proxy, "SSID");
    wpa_var = g_dbus_proxy_get_cached_property(bss_proxy, "WPA");
    rsn_var = g_dbus_proxy_get_cached_property(bss_proxy, "RSN");
    freq_var = g_dbus_proxy_get_cached_property(bss_proxy, "Frequency");
    signal_var = g_dbus_proxy_get_cached_property(bss_proxy, "Signal");
    rates_var = g_dbus_proxy_get_cached_property(bss_proxy, "Rates");

    std::string bssid = bssid_var ? byte_array_to_hex(bssid_var) : "";
    std::string ssid = ssid_var ? byte_array_to_string(ssid_var) : "";
    std::string wpa = wpa_var ? "yes" : "no";
    std::string wpa2 = rsn_var ? "yes" : "no";

    uint16_t freq = 0;
    if (freq_var) {
        freq = g_variant_get_uint16(freq_var);
    }

    int16_t signal = 0;
    if (signal_var) {
        signal = g_variant_get_int16(signal_var);
    }

    int maxrate = 0;
    if (rates_var && g_variant_is_of_type(rates_var, G_VARIANT_TYPE("au"))) {
        GVariantIter iter;
        g_variant_iter_init(&iter, rates_var);
        guint32 rate;
        if (g_variant_iter_next(&iter, "u", &rate)) {
            maxrate = rate / 1000000;
        }
    }

    std::cout << "  " << bssid << "  ::  ssid='" << ssid << "'  wpa=" << wpa 
              << "  wpa2=" << wpa2 << "  signal=" << signal 
              << "  rate=" << maxrate << "  freq=" << freq << std::endl;

    // 安全释放所有属性
    if (bssid_var) g_variant_unref(bssid_var);
    if (ssid_var) g_variant_unref(ssid_var);
    if (wpa_var) g_variant_unref(wpa_var);
    if (rsn_var) g_variant_unref(rsn_var);
    if (freq_var) g_variant_unref(freq_var);
    if (signal_var) g_variant_unref(signal_var);
    if (rates_var) g_variant_unref(rates_var);

    // 释放代理对象
    g_object_unref(bss_proxy);
}

// 信号处理函数
static void on_interface_added(GDBusConnection* connection,
                               const gchar* sender_name, 
                               const gchar* object_path, 
                               const gchar* interface_name,
                               const gchar* signal_name, 
                               GVariant* parameters, 
                               gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* iface_path;
    GVariant* properties;
    g_variant_get(parameters, "(o@a{sv})", &iface_path, &properties);

    GVariant* ifname_var = g_variant_lookup_value(properties, "Ifname", G_VARIANT_TYPE_STRING);
    const gchar* ifname = ifname_var ? g_variant_get_string(ifname_var, nullptr) : "unknown";

    std::cout << "InterfaceAdded(" << iface_path << "): Ifname=" << ifname << std::endl;

    if (ifname_var) g_variant_unref(ifname_var);
    g_variant_unref(properties);
    g_free(iface_path);
}

static void on_interface_removed(GDBusConnection* connection,
                                 const gchar* sender_name, 
                                 const gchar* object_path, 
                                 const gchar* interface_name,
                                 const gchar* signal_name, 
                                 GVariant* parameters, 
                                 gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* iface_path;
    g_variant_get(parameters, "(o)", &iface_path);
    std::cout << "InterfaceRemoved(" << iface_path << ")" << std::endl;
    g_free(iface_path);
}

// 修复属性变化处理函数
static void on_properties_changed(GDBusConnection* connection,
                                 const gchar* sender_name, 
                                 const gchar* object_path, 
                                 const gchar* interface_name,
                                 const gchar* signal_name, 
                                 GVariant* parameters, 
                                 gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    // 根据接口类型使用不同的格式字符串
    const gchar* format = nullptr;

    if (g_strcmp0(interface_name, DBUS_PROPERTIES_INTERFACE) == 0) {
        format = "(&s@a{sv}@as)";  // 标准属性接口
    } else {
        format = "(@a{sv})";       // wpa_supplicant 自定义属性接口
    }

    GVariant* changed_properties = nullptr;

    if (g_strcmp0(format, "(@a{sv})") == 0) {
        g_variant_get(parameters, "(@a{sv})", &changed_properties);
    } else {
        const gchar* interface;
        GVariant* invalidated_properties;
        g_variant_get(parameters, format, &interface, &changed_properties, &invalidated_properties);
        g_variant_unref(invalidated_properties);
    }

    if (!changed_properties) return;

    GVariantIter iter;
    g_variant_iter_init(&iter, changed_properties);
    const gchar* key;
    GVariant* value;
    while (g_variant_iter_next(&iter, "{&sv}", &key, &value)) {
        gchar* value_str = g_variant_print(value, TRUE);
        std::cout << "PropertiesChanged: " << key << "=" << value_str << std::endl;
        g_free(value_str);
        g_variant_unref(value);
    }

    g_variant_unref(changed_properties);
}

static void on_scan_done(GDBusConnection* connection,
                         const gchar* sender_name, 
                         const gchar* object_path, 
                         const gchar* interface_name,
                         const gchar* signal_name, 
                         GVariant* parameters, 
                         gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gboolean success;
    g_variant_get(parameters, "(b)", &success);
    std::cout << "Scan done: success=" << (success ? "true" : "false") 
              << " [path=" << object_path << "]" << std::endl;
}

static void on_bss_added(GDBusConnection* connection,
                         const gchar* sender_name, 
                         const gchar* object_path, 
                         const gchar* interface_name,
                         const gchar* signal_name, 
                         GVariant* parameters, 
                         gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* bss_path;
    GVariant* properties;
    g_variant_get(parameters, "(o@a{sv})", &bss_path, &properties);

    std::cout << "BSS added: " << bss_path << std::endl;
    show_bss(bss_path);

    g_variant_unref(properties);
    g_free(bss_path);
}

static void on_bss_removed(GDBusConnection* connection,
                           const gchar* sender_name, 
                           const gchar* object_path, 
                           const gchar* interface_name,
                           const gchar* signal_name, 
                           GVariant* parameters, 
                           gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* bss_path;
    g_variant_get(parameters, "(o)", &bss_path);
    std::cout << "BSS removed: " << bss_path << std::endl;
    g_free(bss_path);
}

static void on_blob_added(GDBusConnection* connection,
                          const gchar* sender_name, 
                          const gchar* object_path, 
                          const gchar* interface_name,
                          const gchar* signal_name, 
                          GVariant* parameters, 
                          gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    const gchar* blob_name;
    g_variant_get(parameters, "(s)", &blob_name);
    std::cout << "BlobAdded(" << blob_name << ")" << std::endl;
}

static void on_blob_removed(GDBusConnection* connection,
                            const gchar* sender_name, 
                            const gchar* object_path, 
                            const gchar* interface_name,
                            const gchar* signal_name, 
                            GVariant* parameters, 
                            gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    const gchar* blob_name;
    g_variant_get(parameters, "(s)", &blob_name);
    std::cout << "BlobRemoved(" << blob_name << ")" << std::endl;
}

static void on_network_added(GDBusConnection* connection,
                             const gchar* sender_name, 
                             const gchar* object_path, 
                             const gchar* interface_name,
                             const gchar* signal_name, 
                             GVariant* parameters, 
                             gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* network_path;
    GVariant* properties;
    g_variant_get(parameters, "(o@a{sv})", &network_path, &properties);
    std::cout << "NetworkAdded(" << network_path << ")" << std::endl;

    g_variant_unref(properties);
    g_free(network_path);
}

static void on_network_removed(GDBusConnection* connection,
                               const gchar* sender_name, 
                               const gchar* object_path, 
                               const gchar* interface_name,
                               const gchar* signal_name, 
                               GVariant* parameters, 
                               gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* network_path;
    g_variant_get(parameters, "(o)", &network_path);
    std::cout << "NetworkRemoved(" << network_path << ")" << std::endl;
    g_free(network_path);
}

static void on_network_selected(GDBusConnection* connection,
                                const gchar* sender_name, 
                                const gchar* object_path, 
                                const gchar* interface_name,
                                const gchar* signal_name, 
                                GVariant* parameters, 
                                gpointer user_data) {
    if (!parameters) return;

    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;

    gchar* network_path;
    g_variant_get(parameters, "(o)", &network_path);
    std::cout << "NetworkSelected(" << network_path << ")" << std::endl;
    g_free(network_path);
}

// 注册全局信号
void register_global_signals() {
    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACE,
        "InterfaceAdded",
        WPAS_DBUS_OPATH,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_interface_added
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACE,
        "InterfaceRemoved",
        WPAS_DBUS_OPATH,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_interface_removed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACE,
        "PropertiesChanged",
        WPAS_DBUS_OPATH,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_properties_changed
    );
}

// 注册接口特定信号
void register_interface_signals(const gchar* iface_path) {
    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "ScanDone",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_scan_done
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BSSAdded",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_bss_added
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BSSRemoved",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_bss_removed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BlobAdded",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_blob_added
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BlobRemoved",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_blob_removed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "NetworkAdded",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_network_added
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "NetworkRemoved",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_network_removed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "NetworkSelected",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_network_selected
    );

    // 使用标准的 PropertiesChanged 接口
    subscribe_signal(
        WPAS_DBUS_SERVICE,
        DBUS_PROPERTIES_INTERFACE,
        "PropertiesChanged",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_properties_changed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        DBUS_PROPERTIES_INTERFACE,
        "PropertiesChanged",
        nullptr,
        WPAS_DBUS_BSS_INTERFACE,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_properties_changed
    );

    subscribe_signal(
        WPAS_DBUS_SERVICE,
        DBUS_PROPERTIES_INTERFACE,
        "PropertiesChanged",
        nullptr,
        WPAS_DBUS_NETWORK_INTERFACE,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_properties_changed
    );
}

int main(int argc, char* argv[]) {
    // 连接到系统总线
    GError* error = nullptr;
    bus_connection = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error);
    if (!bus_connection) {
        std::cerr << "Failed to connect to system bus: " << error->message << std::endl;
        g_error_free(error);
        return 1;
    }

    // 创建全局代理
    global_proxy = g_dbus_proxy_new_sync(
        bus_connection,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_OPATH,
        WPAS_DBUS_INTERFACE,
        nullptr,
        &error
    );

    if (!global_proxy) {
        std::cerr << "Failed to create global proxy: " << error->message << std::endl;
        g_error_free(error);
        g_object_unref(bus_connection);
        return 1;
    }

    // 注册全局信号
    register_global_signals();

    // 如果没有提供接口名，则列出所有接口并退出
    if (argc < 2) {
        list_interfaces();
        g_object_unref(global_proxy);
        g_object_unref(bus_connection);
        return 0;
    }

    const gchar* ifname = argv[1];

    // 获取接口路径
    GVariant* iface_path_var = g_dbus_proxy_call_sync(
        global_proxy,
        "GetInterface",
        g_variant_new("(s)", ifname),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error
    );

    if (!iface_path_var) {
        std::cerr << "Failed to get interface path for " << ifname << ": " << error->message << std::endl;
        g_error_free(error);
        g_object_unref(global_proxy);
        g_object_unref(bus_connection);
        return 1;
    }

    gchar* iface_path;
    g_variant_get(iface_path_var, "(o)", &iface_path);
    g_variant_unref(iface_path_var);

    // 注册接口特定信号
    register_interface_signals(iface_path);

    // 创建并运行主循环
    main_loop = g_main_loop_new(nullptr, FALSE);
    std::cout << "Listening for signals on interface " << ifname << " (" << iface_path << ")..." << std::endl;
    g_main_loop_run(main_loop);

    // 清理资源
    unsubscribe_all_signals();  // 取消所有信号订阅
    g_free(iface_path);
    g_object_unref(global_proxy);
    g_object_unref(bus_connection);
    g_main_loop_unref(main_loop);

    return 0;
}