#include <glib.h>
#include <gio/gio.h>
#include <iostream>
#include <vector>
#include <iomanip>
#include <cctype>

// D-Bus 常量定义
const gchar* WPAS_DBUS_SERVICE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_OPATH = "/fi/w1/wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACES_INTERFACE = "fi.w1.wpa_supplicant1.Interface";
const gchar* WPAS_DBUS_BSS_INTERFACE = "fi.w1.wpa_supplicant1.BSS";

// 全局变量
GMainLoop* loop = nullptr;
GDBusConnection* bus = nullptr;
GDBusProxy* global_proxy = nullptr;
GDBusProxy* interface_proxy = nullptr;

// 辅助函数：将字节数组转换为字符串
gchar* byte_array_to_string(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_BYTESTRING)) {
        return g_strdup("invalid");
    }
    
    gsize len;
    const guint8* data = static_cast<const guint8*>(g_variant_get_fixed_array(var, &len, sizeof(guint8)));
    if (!data || len == 0) {
        return g_strdup("");
    }
    
    GString* result = g_string_new("");
    for (gsize i = 0; i < len; i++) {
        if (std::isprint(data[i]) && data[i] != '\\') {
            g_string_append_c(result, static_cast<char>(data[i]));
        } else {
            gchar* hex = g_strdup_printf("\\x%02x", static_cast<unsigned char>(data[i]));
            g_string_append(result, hex);
            g_free(hex);
        }
    }
    return g_string_free(result, FALSE);
}

// 辅助函数：将 MAC 地址数组转换为字符串
gchar* mac_address_to_string(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_BYTESTRING)) {
        return g_strdup("invalid");
    }
    
    gsize len;
    const guint8* data = static_cast<const guint8*>(g_variant_get_fixed_array(var, &len, sizeof(guint8)));
    if (!data || len != 6) {
        return g_strdup("invalid");
    }
    
    GString* result = g_string_new(NULL);
    for (gsize i = 0; i < len; i++) {
        if (i > 0) g_string_append_c(result, ':');
        g_string_append_printf(result, "%02x", data[i]);
    }
    return g_string_free(result, FALSE);
}

// 列出所有接口
void list_interfaces() {
    GError* error = nullptr;
    GVariant* ifaces = g_dbus_proxy_get_cached_property(global_proxy, "Interfaces");
    
    if (!ifaces) {
        std::cerr << "Failed to get Interfaces property" << std::endl;
        return;
    }
    
    if (!g_variant_is_of_type(ifaces, G_VARIANT_TYPE("ao"))) {
        std::cerr << "Invalid Interfaces property type" << std::endl;
        g_variant_unref(ifaces);
        return;
    }
    
    GVariantIter iter;
    g_variant_iter_init(&iter, ifaces);
    
    gchar* path;
    while (g_variant_iter_next(&iter, "o", &path)) {
        GDBusProxy* iface_proxy = g_dbus_proxy_new_sync(
            bus,
            G_DBUS_PROXY_FLAGS_NONE,
            nullptr,
            WPAS_DBUS_SERVICE,
            path,
            WPAS_DBUS_INTERFACES_INTERFACE,
            nullptr,
            &error
        );
        
        if (!iface_proxy) {
            std::cerr << "Failed to create interface proxy: " << error->message << std::endl;
            g_error_free(error);
            error = nullptr;
            g_free(path);
            continue;
        }
        
        GVariant* ifname_var = g_dbus_proxy_get_cached_property(iface_proxy, "Ifname");
        if (ifname_var) {
            const gchar* ifname = g_variant_get_string(ifname_var, nullptr);
            std::cout << "Interface: " << ifname << std::endl;
            g_variant_unref(ifname_var);
        }
        
        g_object_unref(iface_proxy);
        g_free(path);
    }
    
    g_variant_unref(ifaces);
}

// 安全获取整数属性
gint16 safe_get_int16(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_INT16)) {
        return 0;
    }
    return g_variant_get_int16(var);
}

// 安全获取uint16属性
guint16 safe_get_uint16(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_UINT16)) {
        return 0;
    }
    return g_variant_get_uint16(var);
}

// 安全获取uint32属性
guint32 safe_get_uint32(GVariant* var) {
    if (!var || !g_variant_is_of_type(var, G_VARIANT_TYPE_UINT32)) {
        return 0;
    }
    return g_variant_get_uint32(var);
}

// 显示 BSS 信息
void show_bss(const gchar* bss_path) {
    GError* error = nullptr;
    GDBusProxy* bss_proxy = g_dbus_proxy_new_sync(
        bus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        bss_path,
        WPAS_DBUS_BSS_INTERFACE,
        nullptr,
        &error
    );
    
    if (!bss_proxy) {
        std::cerr << "Failed to create BSS proxy: " << error->message << std::endl;
        if (error) g_error_free(error);
        return;
    }
    
    // 获取 BSSID
    GVariant* bssid_var = g_dbus_proxy_get_cached_property(bss_proxy, "BSSID");
    gchar* bssid = bssid_var ? mac_address_to_string(bssid_var) : g_strdup("unknown");
    
    // 获取 SSID
    GVariant* ssid_var = g_dbus_proxy_get_cached_property(bss_proxy, "SSID");
    gchar* ssid = ssid_var ? byte_array_to_string(ssid_var) : g_strdup("unknown");
    
    // 检查 WPA
    const gchar* wpa = "no";
    GVariant* wpa_var = g_dbus_proxy_get_cached_property(bss_proxy, "WPA");
    if (wpa_var && g_variant_is_of_type(wpa_var, G_VARIANT_TYPE("a{sv}"))) {
        GVariant* key_mgmt = g_variant_lookup_value(wpa_var, "KeyMgmt", G_VARIANT_TYPE("as"));
        if (key_mgmt) {
            if (g_variant_n_children(key_mgmt) > 0) {
                wpa = "yes";
            }
            g_variant_unref(key_mgmt);
        }
    }
    
    // 检查 RSN (WPA2)
    const gchar* wpa2 = "no";
    GVariant* rsn_var = g_dbus_proxy_get_cached_property(bss_proxy, "RSN");
    if (rsn_var && g_variant_is_of_type(rsn_var, G_VARIANT_TYPE("a{sv}"))) {
        GVariant* key_mgmt = g_variant_lookup_value(rsn_var, "KeyMgmt", G_VARIANT_TYPE("as"));
        if (key_mgmt) {
            if (g_variant_n_children(key_mgmt) > 0) {
                wpa2 = "yes";
            }
            g_variant_unref(key_mgmt);
        }
    }
    
    // 获取信号强度
    GVariant* signal_var = g_dbus_proxy_get_cached_property(bss_proxy, "Signal");
    gint16 signal = safe_get_int16(signal_var);
    
    // 获取频率
    GVariant* freq_var = g_dbus_proxy_get_cached_property(bss_proxy, "Frequency");
    guint16 freq = safe_get_uint16(freq_var);
    
    // 获取最大速率 - 使用更安全的方式
    guint maxrate = 0;
    GVariant* rates_var = g_dbus_proxy_get_cached_property(bss_proxy, "Rates");
    if (rates_var && g_variant_is_of_type(rates_var, G_VARIANT_TYPE("au"))) {
        gsize n_rates = g_variant_n_children(rates_var);
        if (n_rates > 0) {
            GVariant* first_rate = g_variant_get_child_value(rates_var, 0);
            if (first_rate) {
                maxrate = safe_get_uint32(first_rate) / 1000; // 转换为 Mbps
                g_variant_unref(first_rate);
            }
        }
    }
    
    // 打印结果
    std::cout << "  " << bssid << " :: ssid='" << ssid << "' wpa=" << wpa
              << " wpa2=" << wpa2 << " signal=" << signal << "dBm rate=" 
              << maxrate << "Mbps freq=" << freq << "MHz" << std::endl;
    
    // 清理资源
    g_free(bssid);
    g_free(ssid);
    if (bssid_var) g_variant_unref(bssid_var);
    if (ssid_var) g_variant_unref(ssid_var);
    if (wpa_var) g_variant_unref(wpa_var);
    if (rsn_var) g_variant_unref(rsn_var);
    if (signal_var) g_variant_unref(signal_var);
    if (freq_var) g_variant_unref(freq_var);
    if (rates_var) g_variant_unref(rates_var);
    g_object_unref(bss_proxy);
}

// 信号处理函数
void on_signal(GDBusConnection* connection, 
               const gchar* sender_name,
               const gchar* object_path,
               const gchar* interface_name,
               const gchar* signal_name,
               GVariant* parameters,
               gpointer user_data) {
    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)user_data;

    if (g_strcmp0(signal_name, "PropertiesChanged") == 0) {
        // 修正参数解析：wpa_supplicant 使用 (a{sv}) 格式
        if (g_variant_n_children(parameters) > 0) {
            GVariant* props = g_variant_get_child_value(parameters, 0);
            if (props && g_variant_is_of_type(props, G_VARIANT_TYPE("a{sv}"))) {
                GVariant* state = g_variant_lookup_value(props, "State", G_VARIANT_TYPE_STRING);
                if (state) {
                    std::cout << "PropertiesChanged: State: " << g_variant_get_string(state, nullptr) << std::endl;
                    g_variant_unref(state);
                }
            }
            if (props) g_variant_unref(props);
        }
    }
    else if (g_strcmp0(signal_name, "ScanDone") == 0) {
        gboolean success = FALSE;
        if (g_variant_n_children(parameters) > 0) {
            GVariant* child = g_variant_get_child_value(parameters, 0);
            if (child && g_variant_is_of_type(child, G_VARIANT_TYPE_BOOLEAN)) {
                success = g_variant_get_boolean(child);
            }
            if (child) g_variant_unref(child);
        }
        std::cout << "Scan done: success=" << (success ? "true" : "false") << std::endl;

        // 获取扫描结果 - 使用属性而不是方法
        GVariant* bsss = g_dbus_proxy_get_cached_property(interface_proxy, "BSSs");
        if (!bsss) {
            std::cerr << "Failed to get BSSs property" << std::endl;
        } else {
            if (g_variant_is_of_type(bsss, G_VARIANT_TYPE("ao"))) {
                gsize n_bss = g_variant_n_children(bsss);
                
                std::cout << "Scanned wireless networks (" << n_bss << " found):" << std::endl;
                for (gsize i = 0; i < n_bss; i++) {
                    GVariant* bss_path_var = g_variant_get_child_value(bsss, i);
                    if (bss_path_var) {
                        const gchar* bss_path = g_variant_get_string(bss_path_var, nullptr);
                        show_bss(bss_path);
                        g_variant_unref(bss_path_var);
                    }
                }
            }
            g_variant_unref(bsss);
        }
    }
    else if (g_strcmp0(signal_name, "BSSAdded") == 0) {
        // 修正参数解析：(o a{sv})
        if (g_variant_n_children(parameters) >= 1) {
            GVariant* child1 = g_variant_get_child_value(parameters, 0);
            
            if (child1 && g_variant_is_of_type(child1, G_VARIANT_TYPE_OBJECT_PATH)) {
                const gchar* bss_path = g_variant_get_string(child1, nullptr);
                std::cout << "BSS added: " << bss_path << std::endl;
                show_bss(bss_path);
            }
            
            if (child1) g_variant_unref(child1);
        }
    }
    else if (g_strcmp0(signal_name, "BSSRemoved") == 0) {
        // 修正参数解析：(o)
        if (g_variant_n_children(parameters) > 0) {
            GVariant* child = g_variant_get_child_value(parameters, 0);
            if (child && g_variant_is_of_type(child, G_VARIANT_TYPE_OBJECT_PATH)) {
                const gchar* bss_path = g_variant_get_string(child, nullptr);
                std::cout << "BSS removed: " << bss_path << std::endl;
            }
            if (child) g_variant_unref(child);
        }
    }
}

// 扫描完成回调
void on_scan_done(GObject* source, GAsyncResult* res, gpointer user_data) {
    (void)user_data;
    GError* error = nullptr;
    GVariant* result = g_dbus_proxy_call_finish(G_DBUS_PROXY(source), res, &error);
    
    if (error) {
        std::cerr << "Scan failed: " << error->message << std::endl;
        g_error_free(error);
    } else {
        std::cout << "Scan initiated successfully" << std::endl;
        if (result) g_variant_unref(result);
    }
}

int main(int argc, char* argv[]) {
    // 初始化主循环
    loop = g_main_loop_new(nullptr, FALSE);
    
    // 连接到系统总线
    GError* error = nullptr;
    bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error);
    if (!bus) {
        std::cerr << "Failed to connect to system bus: " << error->message << std::endl;
        g_error_free(error);
        return 1;
    }
    
    // 创建全局代理
    global_proxy = g_dbus_proxy_new_sync(
        bus,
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
        g_object_unref(bus);
        return 1;
    }
    
    // 如果没有提供接口名，则列出所有接口
    if (argc < 2) {
        std::cout << "Available interfaces:" << std::endl;
        list_interfaces();
        g_object_unref(global_proxy);
        g_object_unref(bus);
        g_main_loop_unref(loop);
        return 0;
    }
    
    const gchar* ifname = argv[1];
    
    // 尝试获取接口
    GVariant* iface_path_var = g_dbus_proxy_call_sync(
        global_proxy,
        "GetInterface",
        g_variant_new("(s)", ifname),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error
    );
    
    gchar* iface_path = nullptr;
    
    if (iface_path_var) {
        g_variant_get(iface_path_var, "(o)", &iface_path);
        std::cout << "Found existing interface: " << iface_path << std::endl;
        g_variant_unref(iface_path_var);
    } else {
        // 接口不存在，创建新接口
        if (error) {
            g_error_free(error); // 清除之前的错误
            error = nullptr;
        }
        
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&builder, "{sv}", "Ifname", g_variant_new_string(ifname));
        g_variant_builder_add(&builder, "{sv}", "Driver", g_variant_new_string("nl80211"));
        
        iface_path_var = g_dbus_proxy_call_sync(
            global_proxy,
            "CreateInterface",
            g_variant_new("(a{sv})", &builder),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (!iface_path_var) {
            std::cerr << "Failed to create interface: " << error->message << std::endl;
            g_error_free(error);
            g_object_unref(global_proxy);
            g_object_unref(bus);
            g_main_loop_unref(loop);
            return 1;
        }
        
        g_variant_get(iface_path_var, "(o)", &iface_path);
        std::cout << "Created new interface: " << iface_path << std::endl;
        g_variant_unref(iface_path_var);
    }
    
    // 创建接口代理
    interface_proxy = g_dbus_proxy_new_sync(
        bus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        iface_path,
        WPAS_DBUS_INTERFACES_INTERFACE,
        nullptr,
        &error
    );
    
    if (!interface_proxy) {
        std::cerr << "Failed to create interface proxy: " << error->message << std::endl;
        if (error) g_error_free(error);
        g_free(iface_path);
        g_object_unref(global_proxy);
        g_object_unref(bus);
        g_main_loop_unref(loop);
        return 1;
    }
    
    // 注册信号处理
    guint prop_sub_id = g_dbus_connection_signal_subscribe(
        bus,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "PropertiesChanged",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_signal,
        nullptr,
        nullptr
    );
    
    guint scan_done_sub_id = g_dbus_connection_signal_subscribe(
        bus,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "ScanDone",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_signal,
        nullptr,
        nullptr
    );
    
    guint bss_added_sub_id = g_dbus_connection_signal_subscribe(
        bus,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BSSAdded",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_signal,
        nullptr,
        nullptr
    );
    
    guint bss_removed_sub_id = g_dbus_connection_signal_subscribe(
        bus,
        WPAS_DBUS_SERVICE,
        WPAS_DBUS_INTERFACES_INTERFACE,
        "BSSRemoved",
        iface_path,
        nullptr,
        G_DBUS_SIGNAL_FLAGS_NONE,
        on_signal,
        nullptr,
        nullptr
    );
    
    // 开始扫描 - 使用正确的参数格式
    GVariantBuilder scan_builder;
    g_variant_builder_init(&scan_builder, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&scan_builder, "{sv}", "Type", g_variant_new_string("active"));
    
    g_dbus_proxy_call(
        interface_proxy,
        "Scan",
        g_variant_new("(a{sv})", &scan_builder),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        on_scan_done,
        nullptr
    );
    
    // 运行主循环
    g_main_loop_run(loop);
    
    // 清理资源
    g_dbus_connection_signal_unsubscribe(bus, prop_sub_id);
    g_dbus_connection_signal_unsubscribe(bus, scan_done_sub_id);
    g_dbus_connection_signal_unsubscribe(bus, bss_added_sub_id);
    g_dbus_connection_signal_unsubscribe(bus, bss_removed_sub_id);
    
    g_object_unref(interface_proxy);
    g_free(iface_path);
    g_object_unref(global_proxy);
    g_object_unref(bus);
    g_main_loop_unref(loop);
    
    return 0;
}