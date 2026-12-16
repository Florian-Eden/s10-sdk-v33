#include "s10_policy_runner.hpp"

std::shared_ptr<PolicyRunnerBase> make_s10_policy(const std::string& model_path) {
    return std::make_shared<S10PolicyRunner>("s10_policy", model_path);
}
