#include "services.hpp"
#include "check.hpp"
#include "message.hpp"
#include <initializer_list>
#include <rcutils/format_string.h>
#include <rcl_interfaces/msg/parameter.h>
#include <rcl_interfaces/msg/parameter_descriptor.h>
#include <rcl_interfaces/msg/parameter_value.h>
#include <rcl_interfaces/msg/set_parameters_result.h>
#include <rcl_interfaces/msg/parameter_event.h>
#include <rcl_interfaces/msg/parameter_type.h>
#include <rcl_interfaces/srv/describe_parameters.h>
#include <rcl_interfaces/srv/get_parameters.h>
#include <rcl_interfaces/srv/get_parameter_types.h>
#include <rcl_interfaces/srv/list_parameters.h>
#include <rcl_interfaces/srv/set_parameters.h>
#include <rcl_interfaces/srv/set_parameters_atomically.h>
#include <rosidl_runtime_c/primitives_sequence_functions.h>
#include <rosidl_runtime_c/string_functions.h>
#include <rcutils/logging_macros.h>
#include <cstring>

namespace s10 {
namespace {
using Value = rcl_interfaces__msg__ParameterValue;
using Parameter = rcl_interfaces__msg__Parameter;
using Result = rcl_interfaces__msg__SetParametersResult;
using String = rosidl_runtime_c__String;
constexpr int boolean = rcl_interfaces__msg__ParameterType__PARAMETER_BOOL;
constexpr int integer = rcl_interfaces__msg__ParameterType__PARAMETER_INTEGER;
constexpr int string = rcl_interfaces__msg__ParameterType__PARAMETER_STRING;
struct Spec {
    const char *name, *description;
    uint8_t type;
    int depth;
    const char* text;
};
#define S10_POLICY(topic, role, key, type, depth, text) \
    {"qos_overrides." topic "." role "." key, "qos policy {" key "} for " role " {" topic "}", type, depth, text}
#define S10_PROFILE(topic, role, depth, reliability) \
    S10_POLICY(topic, role, "depth", integer, depth, ""), \
    S10_POLICY(topic, role, "durability", string, 0, "volatile"), \
    S10_POLICY(topic, role, "history", string, 0, "keep_last"), \
    S10_POLICY(topic, role, "reliability", string, 0, reliability)
// Lexicographic order for list_parameters. Clock overrides are declared lazily.
constexpr Spec params[] = {
    S10_PROFILE("/clock", "subscription", 1, "best_effort"),
    S10_PROFILE("/parameter_events", "publisher", 1000, "reliable"),
    {"use_sim_time", "", boolean, 0, ""}
};
#undef S10_POLICY
#undef S10_PROFILE
constexpr int sim = 8;
void require(bool success) { if (!success) throw std::bad_alloc(); }
void assign(String& out, const char* text) { require(rosidl_runtime_c__String__assign(&out, text)); }
// Use the ROS allocator for the diagnostic, sized for the complete
// parameter name. rcutils_format_string's default limit can truncate it.
void explain(String& out, const char* prefix, const char* field, const char* suffix) {
    const auto allocator = rcutils_get_default_allocator();
    const auto limit = strlen(prefix) + strlen(field) + strlen(suffix) + 1;
    char* text = rcutils_format_string_limit(allocator, limit, "%s%s%s", prefix, field, suffix);
    require(text != nullptr);
    bool ok = rosidl_runtime_c__String__assign(&out, text);
    allocator.deallocate(text, allocator.state);
    require(ok);
}
void value(Value& v, int id, bool enabled) {
    auto& spec = params[id];
    v.type = spec.type;
    v.integer_value = spec.depth;
    assign(v.string_value, spec.text);
    v.bool_value = id == sim && enabled;
}
int find(const char* name, bool declared) {
    for (int i = declared ? 0 : 4; i <= sim; ++i)
        if (strcmp(params[i].name, name) == 0) return i;
    return -1;
}
bool matches(const rcl_interfaces__srv__ListParameters_Request& req, const char* name) {
    auto within = [&req](const char* s) {
        if (!req.depth) return true;
        uint64_t count = 0;
        for (; *s; ++s) if (*s == '.') ++count;
        return count < req.depth;
    };
    if (!req.prefixes.size) return within(name);
    for (size_t i = 0; i < req.prefixes.size; ++i) {
        auto& p = req.prefixes.data[i];
        if (strncmp(name, p.data, p.size)) continue;
        if (!name[p.size] || (name[p.size] == '.' && within(name + p.size))) return true;
    }
    return false;
}
void list(const rcl_interfaces__srv__ListParameters_Request& req,
          rcl_interfaces__msg__ListParametersResult& out, bool declared) {
    const char* names[9];
    const char* parents[2];
    size_t count = 0, prefixes = 0;
    int previous = -1;
    for (int i = declared ? 0 : 4; i <= sim; ++i) {
        auto name = params[i].name;
        if (!matches(req, name)) continue;
        names[count++] = name;
        if (i != sim && previous != i / 4) {
            parents[prefixes++] = name;
            previous = i / 4;
        }
    }
    require(rosidl_runtime_c__String__Sequence__init(&out.names, count));
    require(rosidl_runtime_c__String__Sequence__init(&out.prefixes, prefixes));
    for (size_t i = 0; i < count; ++i) assign(out.names.data[i], names[i]);
    for (size_t i = 0; i < prefixes; ++i)
        require(rosidl_runtime_c__String__assignn(&out.prefixes.data[i], parents[i],
            strrchr(parents[i], '.') - parents[i]));
}
bool known(const rosidl_runtime_c__String__Sequence& names, bool declared, const char* action) {
    for (size_t i = 0; i < names.size; ++i) {
        auto name = names.data[i].data;
        if (find(name, declared) >= 0) continue;
        RCUTILS_LOG_WARN_NAMED("rclcpp", "Failed to %s: %s", action, name);
        return false;
    }
    return true;
}
bool valid(Result& result, const Parameter& p, bool declared, bool atomic) {
    int id = find(p.name.data, declared);
    result.successful = false;
    if (id != sim) {
        explain(result.reason, "parameter '", p.name.data, id < 0 ?
            "' cannot be set because it was not declared" :
            "' cannot be set because it is read-only");
        if (id < 0) {
            RCUTILS_LOG_WARN_NAMED("rclcpp", "Failed to set %s: %s",
                atomic ? "parameters atomically" : "parameter", result.reason.data);
            if (atomic) assign(result.reason, "One or more parameters were not declared before setting");
        }
        return false;
    }
    if (p.value.type == rcl_interfaces__msg__ParameterType__PARAMETER_NOT_SET) {
        assign(result.reason, "cannot undeclare an statically typed parameter");
        return false;
    }
    if (p.value.type != boolean) {
        constexpr const char* types[] = {"not set", "bool", "integer", "double", "string",
            "byte_array", "bool_array", "integer_array", "double_array", "string_array"};
        auto type = p.value.type < 10 ? types[p.value.type] : "unknown";
        explain(result.reason, "Wrong parameter type, parameter {use_sim_time} is of type {bool}, setting it to {",
                type, "} is not allowed.");
        return false;
    }
    result.successful = true;
    return true;
}
}  // namespace

void Services::publish(int id, bool created, const rcl_interfaces__msg__Parameter__Sequence* changes) {
    Message<rcl_interfaces__msg__ParameterEvent, rcl_interfaces__msg__ParameterEvent__destroy>
        owner(rcl_interfaces__msg__ParameterEvent__create());
    auto* msg = owner.get();
    assign(msg->node, rcl_node_get_fully_qualified_name(&node));
    auto& out = created ? msg->new_parameters : msg->changed_parameters;
    // One event per successful transaction, including repeated keys and empty sets.
    require(rcl_interfaces__msg__Parameter__Sequence__init(&out, changes ? changes->size : 1));
    for (size_t i = 0; i < out.size; ++i) {
        assign(out.data[i].name, params[id].name);
        value(out.data[i].value, id, changes ? changes->data[i].value.bool_value : use_sim_time);
    }
    rcl_time_point_value_t now;
    check_rcl(rcl_clock_get_now(&time, &now));
    msg->stamp.sec = now / 1000000000;
    msg->stamp.nanosec = now % 1000000000;
    check_rcl(rcl_publish(&publisher, msg, nullptr));
}
void Services::init_services() {
    auto options = rcl_service_get_default_options();
#define REGISTER(index, type, name) \
    check_rcl(rcl_service_init(&services[index], &node, \
        ROSIDL_GET_SRV_TYPE_SUPPORT(rcl_interfaces, srv, type), "~/" #name, &options))
    REGISTER(0, ListParameters, list_parameters);
    REGISTER(1, DescribeParameters, describe_parameters);
    REGISTER(2, GetParameters, get_parameters);
    REGISTER(3, GetParameterTypes, get_parameter_types);
    REGISTER(4, SetParameters, set_parameters);
    REGISTER(5, SetParametersAtomically, set_parameters_atomically);
#undef REGISTER
}

void Services::take_request(size_t i) {
    rmw_request_id_t header{};
    auto invoke = [&](auto* request, auto* response, auto handler) {
        if (!request || !response) throw std::bad_alloc();
        auto ret = rcl_take_request(&services[i], &header, request);
        if (ret == RCL_RET_SERVICE_TAKE_FAILED) return;
        check_rcl(ret);
        handler(*request, *response);
        check_rcl(rcl_send_response(&services[i], &header, response));
    };
#define ALLOCATE(type, name) \
    Message<rcl_interfaces__srv__##type, rcl_interfaces__srv__##type##__destroy> \
        name(rcl_interfaces__srv__##type##__create())
#define SERVE(index, type, ...) \
    case index: { \
        ALLOCATE(type##_Request, request); \
        ALLOCATE(type##_Response, response); \
        invoke(request.get(), response.get(), [&](const auto& req, auto& res) __VA_ARGS__); \
        break; \
    }
    switch (i) {
    SERVE(0, ListParameters, {
        list(req, res.result, declared);
    })
    SERVE(1, DescribeParameters, {
        if (!known(req.names, declared, "describe parameters")) return;
        require(rcl_interfaces__msg__ParameterDescriptor__Sequence__init(&res.descriptors, req.names.size));
        for (size_t j = 0; j < req.names.size; ++j) {
            int id = find(req.names.data[j].data, declared);
            auto& desc = res.descriptors.data[j];
            assign(desc.name, params[id].name);
            assign(desc.description, params[id].description);
            desc.type = params[id].type;
            desc.read_only = id != sim;
        }
    })
    SERVE(2, GetParameters, {
        if (!known(req.names, declared, "get parameters")) return;
        require(rcl_interfaces__msg__ParameterValue__Sequence__init(&res.values, req.names.size));
        for (size_t j = 0; j < req.names.size; ++j)
            value(res.values.data[j], find(req.names.data[j].data, declared), use_sim_time);
    })
    SERVE(3, GetParameterTypes, {
        if (!known(req.names, declared, "get parameter types")) return;
        require(rosidl_runtime_c__uint8__Sequence__init(&res.types, req.names.size));
        for (size_t j = 0; j < req.names.size; ++j)
            res.types.data[j] = params[find(req.names.data[j].data, declared)].type;
    })
    SERVE(4, SetParameters, {
        require(rcl_interfaces__msg__SetParametersResult__Sequence__init(&res.results, req.parameters.size));
        for (size_t j = 0; j < req.parameters.size; ++j) {
            auto& p = req.parameters.data[j];
            if (!valid(res.results.data[j], p, declared, false)) continue;
            use_sim_time = p.value.bool_value;
            publish(sim, false);
        }
    })
    SERVE(5, SetParametersAtomically, {
        res.result.successful = true;
        // Humble checks declarations and read-only flags before validating types.
        for (size_t j = 0; j < req.parameters.size; ++j) {
            auto& entry = req.parameters.data[j];
            if (find(entry.name.data, declared) != sim) {
                valid(res.result, entry, declared, true);
                return;
            }
        }
        for (size_t j = 0; j < req.parameters.size; ++j)
            if (!valid(res.result, req.parameters.data[j], declared, true)) return;
        if (req.parameters.size) use_sim_time = req.parameters.data[req.parameters.size - 1].value.bool_value;
        publish(sim, false, &req.parameters);
    })
    }
#undef SERVE
#undef ALLOCATE
}
}  // namespace s10
