#pragma once
#include "onnxruntime_c_api.h"
#include <stdexcept>
#include <cstring>

namespace s10 {
// Each result pointer is owned before any subsequent runtime call can throw.
class Session {
    const OrtApi* api = OrtGetApiBase()->GetApi(ORT_API_VERSION);
    OrtEnv* env = nullptr;
    OrtSessionOptions* options = nullptr;
    OrtSession* session = nullptr;
    OrtMemoryInfo* memory = nullptr;
    void check(OrtStatus* status) const {
        if (!status) return;
        const std::runtime_error error(api->GetErrorMessage(status));
        api->ReleaseStatus(status);
        throw error;
    }
public:
    Session() {
        if (!api) throw std::runtime_error("Unsupported ONNX Runtime API version");
    }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() {
        api->ReleaseSession(session);
        api->ReleaseSessionOptions(options);
        api->ReleaseMemoryInfo(memory);
        api->ReleaseEnv(env);
    }
    void load(const char* path) {
        check(api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "S10PolicyRunner", &env));
        check(api->CreateSessionOptions(&options));
        check(api->SetIntraOpNumThreads(options, 4));
        check(api->SetSessionGraphOptimizationLevel(options, ORT_ENABLE_EXTENDED));
        check(api->CreateSession(env, path, options, &session));
        check(api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &memory));
    }
    void infer(float* observation, int n, int columns, float* action, int count) const {
        struct Tensor {
            const OrtApi* api;
            OrtValue* value = nullptr;
            ~Tensor() { api->ReleaseValue(value); }
        } input{api}, output{api};
        const int64_t shape[] = {1, columns};
        check(api->CreateTensorWithDataAsOrtValue(memory, observation, n*sizeof(float),
              shape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &input.value));
        const OrtValue* values[] = {input.value};
        const char* inputs[] = {"obs"};
        const char* outputs[] = {"actions"};
        check(api->Run(session, nullptr, inputs, values, 1, outputs, 1, &output.value));
        void* data = nullptr;
        check(api->GetTensorMutableData(output.value, &data));
        std::memcpy(action, data, count*sizeof(float));
    }
};
}  // namespace s10
