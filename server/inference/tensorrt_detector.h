#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "inference/detection.h"
#include "inference/preprocess.h"

namespace nvinfer1 {
class ICudaEngine;
class IExecutionContext;
class IRuntime;
}  // namespace nvinfer1

namespace svss {

class YoloTensorRTDetector {
public:
    YoloTensorRTDetector();
    ~YoloTensorRTDetector();

    YoloTensorRTDetector(const YoloTensorRTDetector&) = delete;
    YoloTensorRTDetector& operator=(const YoloTensorRTDetector&) = delete;

    bool loadEngine(const std::string& engine_path);
    bool infer(const TensorInput& input, std::vector<Detection>& detections);
    bool loaded() const;
    void setThresholds(float confidence_threshold, float nms_threshold);

private:
    struct DeviceBuffer {
        void* data = nullptr;
        std::size_t bytes = 0;
    };

    struct BindingInfo {
        std::string name;
        bool is_input = false;
        std::vector<int64_t> shape;
        std::size_t element_count = 0;
        std::size_t byte_size = 0;
        int data_type = -1;
    };

    struct InferDeleter {
        void operator()(nvinfer1::IRuntime* ptr) const;
        void operator()(nvinfer1::ICudaEngine* ptr) const;
        void operator()(nvinfer1::IExecutionContext* ptr) const;
    };

    bool initializeBindings();
    void releaseDeviceBuffers();
    bool allocateDeviceBuffer(DeviceBuffer& buffer, std::size_t bytes);
    bool postprocessYoloV8(const TensorInput& input, std::vector<Detection>& detections) const;

    std::unique_ptr<nvinfer1::IRuntime, InferDeleter> runtime_;
    std::unique_ptr<nvinfer1::ICudaEngine, InferDeleter> engine_;
    std::unique_ptr<nvinfer1::IExecutionContext, InferDeleter> context_;
    std::string engine_path_;
    std::vector<BindingInfo> bindings_;
    std::vector<DeviceBuffer> device_buffers_;
    std::vector<void*> binding_ptrs_;
    std::vector<float> output_host_;
    void* cuda_stream_ = nullptr;
    int input_binding_index_ = -1;
    int output_binding_index_ = -1;
    std::size_t input_element_count_ = 0;
    float confidence_threshold_ = 0.45F;
    float nms_threshold_ = 0.35F;
};

}  // namespace svss
