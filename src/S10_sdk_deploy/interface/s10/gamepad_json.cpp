#include "gamepad_json.hpp"
#ifdef S10_RCL
#include "s10_console.h"
#else
#include <iostream>
#endif
#include <stdexcept>
#include <memory>

#ifdef S10_JSONCPP
#include <jsoncpp/json/json.h>
namespace {
using Object = Json::Value;
bool contains(const Object& o, const char* k) { return o.isObject() && o.isMember(k); }
bool integer(const Object& n) { return n.type() == Json::intValue || n.type() == Json::uintValue; }
int as_int(const Object& n) { return n.isUInt64() ? int(n.asUInt64()) : int(n.asInt64()); }
std::optional<float> number(const Object& x) {
    if (x.isNumeric()) return static_cast<float>(x.asDouble());
    return {};
}
Object decode(const char* buf, int len) {
    Json::CharReaderBuilder builder;
    Json::CharReaderBuilder::strictMode(&builder.settings_);
    builder["rejectDupKeys"] = false;
    builder["skipBom"] = true;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    Object doc;
    std::string error;
    if (!reader->parse(buf, buf + len, &doc, &error)) throw std::runtime_error(error);
    return doc;
}
std::string encode(const Object& obj) {
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    builder["emitUTF8"] = true;
    return Json::writeString(builder, obj);
}
bool array(const Object& v) { return v.isArray(); }
std::string key(const Object& v) {
    if (!v.isString()) throw std::runtime_error("Non-string key");
    return v.asString();
}
}
#else
#include "json.hpp"
namespace {
using Object = nlohmann::json;
bool contains(const Object& o, const char* k) { return o.contains(k); }
bool integer(const Object& n) { return n.is_number_integer(); }
int as_int(const Object& n) { return n.get<int>(); }
std::optional<float> number(const Object& x) {
    if (x.is_number()) return x.get<float>();
    return {};
}
Object decode(const char* buf, int len) { return Object::parse(buf, buf + len); }
std::string encode(const Object& obj) { return obj.dump(); }
bool array(const Object& v) { return v.is_array(); }
std::string key(const Object& v) { return v.get<std::string>(); }
}
#endif

namespace s10 {
bool parse(const char* buf, int len, int& type, int& command, GamepadItems& out) {
    if (!buf || len <= 0) return false;
    try {
        const auto doc = decode(buf, len);
        if (!contains(doc, "PatrolDevice")) return false;
        const auto& root = doc["PatrolDevice"];
        if (!contains(root, "Items") || !contains(root, "Type") || !contains(root, "Command") ||
            !integer(root["Type"]) || !integer(root["Command"])) return false;
        type = as_int(root["Type"]);
        command = as_int(root["Command"]);
        const auto& items = root["Items"];
        out = {};
        if ((out.has_x = contains(items, "X"))) out.x = number(items["X"]);
        if ((out.has_y = contains(items, "Y"))) out.y = number(items["Y"]);
        if (contains(items, "Yaw")) out.yaw = number(items["Yaw"]);
        if (contains(items, "KeyList") && array(items["KeyList"])) {
            out.keys.emplace();
            for (const auto& k : items["KeyList"]) out.keys->push_back(key(k));
        }
        return true;
    } catch (const std::exception& e) {
#ifdef S10_RCL
        s10::cerr << "JSON Parse Error: " << e.what() << s10::endl;
#else
        std::cerr << "JSON Parse Error: " << e.what() << std::endl;
#endif
        return false;
    }
}

std::string reply(int type, int command, const std::string& time, int code, const std::string& message) {
    Object doc;
    auto& root = doc["PatrolDevice"];
    root["Type"] = type;
    root["Command"] = command;
    root["Time"] = time;
    root["Items"]["ErrorCode"] = code;
    if (!message.empty()) root["Items"]["ErrorMessage"] = message;
    return encode(doc);
}
}  // namespace s10
