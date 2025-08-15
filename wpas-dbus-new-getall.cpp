#include <glib.h>
#include <gio/gio.h>
#include <iostream>
#include <iomanip>
#include <vector>
#include <cctype>
#include <cstdlib> // for abort()

// D-Bus 常量定义
const gchar* WPAS_DBUS_SERVICE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_OPATH = "/fi/w1/wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACE = "fi.w1.wpa_supplicant1";
const gchar* WPAS_DBUS_INTERFACE_IFACE = "fi.w1.wpa_supplicant1.Interface";
const gchar* WPAS_DBUS_INTERFACE_WPS = "fi.w1.wpa_supplicant1.Interface.WPS";
const gchar* WPAS_DBUS_BSS_INTERFACE = "fi.w1.wpa_supplicant1.BSS";
const gchar* WPAS_DBUS_NETWORK_INTERFACE = "fi.w1.wpa_supplicant1.Network";
const gchar* DBUS_PROPERTIES_INTERFACE = "org.freedesktop.DBus.Properties";

// 安全获取GVariant子值
GVariant* safe_get_child_value(GVariant* value, gsize index) {
    if (!g_variant_check_format_string(value, "(a{sv})", TRUE)) {
        std::cerr << "Error: Invalid variant format" << std::endl;
        return nullptr;
    }
    return g_variant_get_child_value(value, index);
}

// 打印 GVariant 值的辅助函数
void print_gvariant(GVariant* value, int indent = 0) {
    if (!value) {
        std::cout << "<null>";
        return;
    }

    const gchar* indent_str = "  ";
    std::string prefix;
    for (int i = 0; i < indent; i++) {
        prefix += indent_str;
    }

    const gchar* type_str = g_variant_get_type_string(value);

    // 处理字典类型 (a{sv})
    if (g_variant_is_of_type(value, G_VARIANT_TYPE_VARDICT) || 
        g_str_equal(type_str, "a{sv}")) {
        GVariantIter iter;
        g_variant_iter_init(&iter, value);
        std::cout << prefix << "{\n";
        const gchar* key;
        GVariant* val;
        bool first = true;
        while (g_variant_iter_next(&iter, "{&sv}", &key, &val)) {
            if (!first) std::cout << ",\n";
            first = false;
            std::cout << prefix << indent_str << key << ": ";
            print_gvariant(val, indent + 1);
            g_variant_unref(val);
        }
        std::cout << "\n" << prefix << "}";
    }
    // 处理字典数组 (aa{sv})
    else if (g_str_equal(type_str, "aa{sv}")) {
        GVariantIter iter;
        g_variant_iter_init(&iter, value);
        std::cout << prefix << "[\n";
        GVariant* child;
        bool first = true;
        while ((child = g_variant_iter_next_value(&iter))) {
            if (!first) std::cout << ",\n";
            first = false;
            print_gvariant(child, indent + 1);
            g_variant_unref(child);
        }
        std::cout << "\n" << prefix << "]";
    }
    // 处理字符串数组 (as)
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING_ARRAY)) {
        GVariantIter iter;
        g_variant_iter_init(&iter, value);
        const gchar* str;
        std::cout << prefix << "[";
        bool first = true;
        while (g_variant_iter_next(&iter, "&s", &str)) {
            if (!first) std::cout << ", ";
            first = false;
            std::cout << "\"" << str << "\"";
        }
        std::cout << "]";
    }
    // 处理对象路径数组 (ao)
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE("ao"))) {
        GVariantIter iter;
        g_variant_iter_init(&iter, value);
        std::cout << prefix << "[";
        const gchar* path;
        bool first = true;
        while (g_variant_iter_next(&iter, "&o", &path)) {
            if (!first) std::cout << ", ";
            first = false;
            std::cout << "ObjectPath: " << path;
        }
        std::cout << "]";
    }
    // 处理字节数组 (ay)
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE("ay"))) {
        gsize size = g_variant_get_size(value);
        if (size == 0) {
            std::cout << prefix << "bytearray[]";
        } else {
            const guint8* data = static_cast<const guint8*>(g_variant_get_data(value));
            std::cout << prefix << "bytearray[";
            for (gsize i = 0; i < size; i++) {
                if (i > 0) std::cout << " ";
                std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0')
                        << static_cast<int>(data[i]);
            }
            std::cout << "]" << std::dec;
        }
    }
    // 处理基本类型
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING)) {
        gsize len;
        const gchar* str = g_variant_get_string(value, &len);
        std::cout << prefix << "\"";
        for (gsize i = 0; i < len; ++i) {
            if (str[i] == '"') std::cout << "\\\"";
            else std::cout << str[i];
        }
        std::cout << "\"";
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_OBJECT_PATH)) {
        std::cout << prefix << "ObjectPath: " << g_variant_get_string(value, nullptr);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) {
        std::cout << prefix << (g_variant_get_boolean(value) ? "true" : "false");
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BYTE)) {
        std::cout << prefix << "0x" << std::hex << static_cast<int>(g_variant_get_byte(value)) << std::dec;
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT16)) {
        std::cout << prefix << g_variant_get_int16(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_UINT16)) {
        std::cout << prefix << g_variant_get_uint16(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT32)) {
        std::cout << prefix << g_variant_get_int32(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_UINT32)) {
        std::cout << prefix << g_variant_get_uint32(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64)) {
        std::cout << prefix << g_variant_get_int64(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_UINT64)) {
        std::cout << prefix << g_variant_get_uint64(value);
    }
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_DOUBLE)) {
        std::cout << prefix << g_variant_get_double(value);
    }
    // 处理普通数组
    else if (g_variant_is_of_type(value, G_VARIANT_TYPE_ARRAY)) {
        GVariantIter iter;
        g_variant_iter_init(&iter, value);
        std::cout << prefix << "[\n";
        GVariant* child;
        bool first = true;
        while ((child = g_variant_iter_next_value(&iter))) {
            if (!first) std::cout << ",\n";
            first = false;
            print_gvariant(child, indent + 1);
            g_variant_unref(child);
        }
        std::cout << "\n" << prefix << "]";
    }
    // 处理其他类型
    else {
        std::cout << prefix << "<Unhandled type: " << type_str << ">";
    }
}

// 获取对象的所有属性
GVariant* get_all_properties(GDBusProxy* proxy, const gchar* interface_name) {
    GError* error = nullptr;

    // 创建属性接口代理
    GDBusProxy* properties_proxy = g_dbus_proxy_new_sync(
        g_dbus_proxy_get_connection(proxy),
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        g_dbus_proxy_get_name(proxy),
        g_dbus_proxy_get_object_path(proxy),
        DBUS_PROPERTIES_INTERFACE,
        nullptr,
        &error
    );

    if (!properties_proxy) {
        std::cerr << "Failed to create properties proxy: " << error->message << std::endl;
        g_error_free(error);
        return nullptr;
    }

    // 调用 GetAll 方法
    GVariant* result = g_dbus_proxy_call_sync(
        properties_proxy,
        "GetAll",
        g_variant_new("(s)", interface_name),
        G_DBUS_CALL_FLAGS_NONE,
        -1,
        nullptr,
        &error
    );

    g_object_unref(properties_proxy);

    if (error) {
        std::cerr << "Error getting properties for " << interface_name << ": " << error->message << std::endl;
        g_error_free(error);
        return nullptr;
    }

    return result;
}

// 打印对象的所有属性
void print_all_properties(GDBusProxy* proxy, const gchar* interface_name) {
    GVariant* result = get_all_properties(proxy, interface_name);
    if (!result) return;

    // 安全地获取属性字典
    GVariant* properties = safe_get_child_value(result, 0);
    if (!properties) {
        g_variant_unref(result);
        return;
    }

    std::cout << "GetAll(" << interface_name << ", " << g_dbus_proxy_get_object_path(proxy) << "):" << std::endl;

    // 确保是字典类型
    if (!g_variant_is_of_type(properties, G_VARIANT_TYPE("a{sv}"))) {
        std::cerr << "  Error: Properties are not in dictionary format" << std::endl;
        g_variant_unref(properties);
        g_variant_unref(result);
        return;
    }

    GVariantIter iter;
    g_variant_iter_init(&iter, properties);

    const gchar* key;
    GVariant* value;
    while (g_variant_iter_next(&iter, "{&sv}", &key, &value)) {
        std::cout << "  " << key << ": ";
        print_gvariant(value);
        std::cout << std::endl;
        if (value) g_variant_unref(value);
    }

    g_variant_unref(properties);
    g_variant_unref(result);
}

// 获取并打印第一个对象的属性
void print_first_object_property(GDBusProxy* iface_proxy, const gchar* property_name, const gchar* interface_name) {
    GError* error = nullptr;
    GVariant* prop_value = g_dbus_proxy_get_cached_property(iface_proxy, property_name);

    if (!prop_value) {
        std::cerr << "Failed to get property " << property_name << std::endl;
        return;
    }

    if (!g_variant_is_of_type(prop_value, G_VARIANT_TYPE("ao"))) {
        std::cerr << "Property " << property_name << " is not an array of object paths" << std::endl;
        g_variant_unref(prop_value);
        return;
    }

    GVariantIter iter;
    g_variant_iter_init(&iter, prop_value);

    gchar* path;
    if (g_variant_iter_next(&iter, "o", &path)) {
        GDBusProxy* obj_proxy = g_dbus_proxy_new_sync(
            g_dbus_proxy_get_connection(iface_proxy),
            G_DBUS_PROXY_FLAGS_NONE,
            nullptr,
            WPAS_DBUS_SERVICE,
            path,
            interface_name,
            nullptr,
            &error
        );
    
        if (error) {
            std::cerr << "Failed to create proxy for " << path << ": " << error->message << std::endl;
            g_error_free(error);
        } else if (obj_proxy) {
            print_all_properties(obj_proxy, interface_name);
            g_object_unref(obj_proxy);
        }
    
        g_free(path);
    }

    g_variant_unref(prop_value);
}

int main(int argc, char* argv[]) {
    // 连接到系统总线
    GError* error = nullptr;
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error);
    if (!bus) {
        std::cerr << "Failed to connect to system bus: " << error->message << std::endl;
        g_error_free(error);
        return 1;
    }

    // 创建全局代理
    GDBusProxy* global_proxy = g_dbus_proxy_new_sync(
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

    // 获取全局属性
    print_all_properties(global_proxy, WPAS_DBUS_INTERFACE);

    // 如果没有提供接口名，则退出
    if (argc < 2) {
        g_object_unref(global_proxy);
        g_object_unref(bus);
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
        g_object_unref(bus);
        return 1;
    }

    gchar* iface_path;
    g_variant_get(iface_path_var, "(o)", &iface_path);
    g_variant_unref(iface_path_var);

    // 创建接口代理
    GDBusProxy* iface_proxy = g_dbus_proxy_new_sync(
        bus,
        G_DBUS_PROXY_FLAGS_NONE,
        nullptr,
        WPAS_DBUS_SERVICE,
        iface_path,
        WPAS_DBUS_INTERFACE_IFACE,
        nullptr,
        &error
    );

    if (!iface_proxy) {
        std::cerr << "Failed to create interface proxy: " << error->message << std::endl;
        g_error_free(error);
        g_free(iface_path);
        g_object_unref(global_proxy);
        g_object_unref(bus);
        return 1;
    }

    // 获取接口属性
    std::cout << "\nGetAll(fi.w1.wpa_supplicant1.Interface, " << iface_path << "):" << std::endl;
    print_all_properties(iface_proxy, WPAS_DBUS_INTERFACE_IFACE);

    // 获取WPS属性
    std::cout << "\nGetAll(fi.w1.wpa_supplicant1.Interface.WPS, " << iface_path << "):" << std::endl;
    print_all_properties(iface_proxy, WPAS_DBUS_INTERFACE_WPS);

    // 获取并打印第一个BSS
    std::cout << "\nGetAll for first BSS:" << std::endl;
    print_first_object_property(iface_proxy, "BSSs", WPAS_DBUS_BSS_INTERFACE);

    // 获取并打印第一个网络
    std::cout << "\nGetAll for first Network:" << std::endl;
    print_first_object_property(iface_proxy, "Networks", WPAS_DBUS_NETWORK_INTERFACE);

    // 清理资源
    g_object_unref(iface_proxy);
    g_free(iface_path);
    g_object_unref(global_proxy);
    g_object_unref(bus);

    return 0;
}