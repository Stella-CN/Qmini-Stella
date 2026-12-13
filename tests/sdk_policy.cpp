// Exercise the SDK inference path without creating a controller or opening devices.
#include "user/onnx_inference.h"
#include <yaml-cpp/yaml.h>

int main() {
    const auto config = YAML::LoadFile("config.yaml");
    const int observations = config["num_observations"].as<int>();
    const int stacks = config["num_stacks"].as<int>();
    const int actions = config["num_actions"].as<int>();

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "qmini-test");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    Ort::Session session(env, "policy.onnx", options);
    const auto output = session.GetOutputTypeInfo(0);
    const auto shape = output.GetTensorTypeAndShapeInfo().GetShape();
    if (shape != std::vector<int64_t>{1, actions}) {
        std::cerr << "policy.onnx output shape does not match config.yaml\n";
        return 1;
    }

    OnnxInference policy;
    policy.init(observations, actions, stacks);
    const auto result = policy.inference(&session, Eigen::VectorXf::Zero(observations * stacks));
    std::cout << "ONNX Runtime " << OrtGetApiBase()->GetVersionString()
              << ", input " << observations * stacks << ", output " << result.size() << '\n';
    return result.allFinite() ? 0 : 1;
}
