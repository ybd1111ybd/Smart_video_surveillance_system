#include "inference/tensorrt_detector.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numeric>
#include <sstream>

#if SVSS_ENABLE_TENSORRT
#include <NvInferRuntime.h>
#include <cuda_runtime_api.h>
#include <NvInfer.h>
#endif

namespace svss {

namespace {

constexpr std::array<const char*, 80> kCocoClassNames = {
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck",
    "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench",
    "bird", "cat", "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra",
    "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
    "skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove",
    "skateboard", "surfboard", "tennis racket", "bottle", "wine glass", "cup",
    "fork", "knife", "spoon", "bowl", "banana", "apple", "sandwich", "orange",
    "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
    "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse",
    "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
    "refrigerator", "book", "clock", "vase", "scissors", "teddy bear",
    "hair drier", "toothbrush",
};

float intersectionOverUnion(const Detection& left, const Detection& right) {
    const float x1 = std::max(left.x1, right.x1);
    const float y1 = std::max(left.y1, right.y1);
    const float x2 = std::min(left.x2, right.x2);
    const float y2 = std::min(left.y2, right.y2);
    const float intersection_width = std::max(0.0F, x2 - x1);
    const float intersection_height = std::max(0.0F, y2 - y1);
    const float intersection = intersection_width * intersection_height;

    const float left_area = std::max(0.0F, left.x2 - left.x1) *
                            std::max(0.0F, left.y2 - left.y1);
    const float right_area = std::max(0.0F, right.x2 - right.x1) *
                             std::max(0.0F, right.y2 - right.y1);
    const float union_area = left_area + right_area - intersection;
    if (union_area <= 0.0F) {
        return 0.0F;
    }
    return intersection / union_area;
}

}  // namespace

void YoloTensorRTDetector::InferDeleter::operator()(nvinfer1::IRuntime* ptr) const {
#if SVSS_ENABLE_TENSORRT
    delete ptr;
#else
    (void)ptr;
#endif
}

void YoloTensorRTDetector::InferDeleter::operator()(nvinfer1::ICudaEngine* ptr) const {
#if SVSS_ENABLE_TENSORRT
    delete ptr;
#else
    (void)ptr;
#endif
}

void YoloTensorRTDetector::InferDeleter::operator()(nvinfer1::IExecutionContext* ptr) const {
#if SVSS_ENABLE_TENSORRT
    delete ptr;
#else
    (void)ptr;
#endif
}

#if SVSS_ENABLE_TENSORRT
namespace {

class TensorRTLogger : public nvinfer1::ILogger {
public:
    void log(Severity severity, const char* message) noexcept override {
        if (severity <= Severity::kWARNING) {
            std::cerr << "[TensorRT] " << message << '\n';
        }
    }
};

TensorRTLogger g_logger;

std::string dimsToString(const std::vector<int64_t>& dims) {
    std::ostringstream oss;
    oss << '[';
    for (std::size_t i = 0; i < dims.size(); ++i) {
        if (i > 0) {
            oss << 'x';
        }
        oss << dims[i];
    }
    oss << ']';
    return oss.str();
}

std::vector<int64_t> toVector(const nvinfer1::Dims& dims) {
    std::vector<int64_t> result;
    result.reserve(static_cast<std::size_t>(dims.nbDims));
    for (int i = 0; i < dims.nbDims; ++i) {
        result.push_back(static_cast<int64_t>(dims.d[i]));
    }
    return result;
}

std::size_t elementCount(const std::vector<int64_t>& dims) {
    if (dims.empty()) {
        return 0;
    }

    std::size_t count = 1;
    for (const int64_t dim : dims) {
        if (dim <= 0) {
            return 0;
        }
        count *= static_cast<std::size_t>(dim);
    }
    return count;
}

std::size_t dataTypeSize(nvinfer1::DataType type) {
    switch (type) {
        case nvinfer1::DataType::kFLOAT:
            return 4;
        case nvinfer1::DataType::kHALF:
            return 2;
        case nvinfer1::DataType::kINT8:
            return 1;
        case nvinfer1::DataType::kINT32:
            return 4;
        case nvinfer1::DataType::kBOOL:
            return 1;
#if NV_TENSORRT_MAJOR >= 8
        case nvinfer1::DataType::kUINT8:
            return 1;
#endif
        default:
            return 0;
    }
}

const char* dataTypeName(nvinfer1::DataType type) {
    switch (type) {
        case nvinfer1::DataType::kFLOAT:
            return "float32";
        case nvinfer1::DataType::kHALF:
            return "float16";
        case nvinfer1::DataType::kINT8:
            return "int8";
        case nvinfer1::DataType::kINT32:
            return "int32";
        case nvinfer1::DataType::kBOOL:
            return "bool";
#if NV_TENSORRT_MAJOR >= 8
        case nvinfer1::DataType::kUINT8:
            return "uint8";
#endif
        default:
            return "unknown";
    }
}

bool checkCuda(cudaError_t status, const char* action) {
    if (status != cudaSuccess) {
        std::cerr << "YoloTensorRTDetector CUDA failed during " << action
                  << ": " << cudaGetErrorString(status) << '\n';
        return false;
    }
    return true;
}

}  // namespace
#endif

YoloTensorRTDetector::YoloTensorRTDetector() = default;

YoloTensorRTDetector::~YoloTensorRTDetector() {
    releaseDeviceBuffers();
}

bool YoloTensorRTDetector::loadEngine(const std::string& engine_path) {
    engine_path_ = engine_path;

    std::ifstream engine_file(engine_path, std::ios::binary);
    if (!engine_file) {
        std::cerr << "YoloTensorRTDetector failed: cannot open engine file "
                  << engine_path << '\n';
        return false;
    }

    std::vector<char> engine_data(
        (std::istreambuf_iterator<char>(engine_file)),
        std::istreambuf_iterator<char>());
    if (engine_data.empty()) {
        std::cerr << "YoloTensorRTDetector failed: empty engine file "
                  << engine_path << '\n';
        return false;
    }

#if SVSS_ENABLE_TENSORRT
    runtime_.reset(nvinfer1::createInferRuntime(g_logger));
    if (!runtime_) {
        std::cerr << "YoloTensorRTDetector failed: cannot create TensorRT runtime\n";
        return false;
    }

    engine_.reset(runtime_->deserializeCudaEngine(engine_data.data(), engine_data.size()));
    if (!engine_) {
        std::cerr << "YoloTensorRTDetector failed: cannot deserialize engine "
                  << engine_path << '\n';
        return false;
    }

    context_.reset(engine_->createExecutionContext());
    if (!context_) {
        std::cerr << "YoloTensorRTDetector failed: cannot create execution context\n";
        return false;
    }

    if (!initializeBindings()) {
        return false;
    }

    std::cout << "YoloTensorRTDetector loaded engine: " << engine_path << '\n';
    return true;
#else
    std::cout << "YoloTensorRTDetector checked engine file without TensorRT runtime: "
              << engine_path << ", bytes=" << engine_data.size() << std::endl;
    return true;
#endif
}

bool YoloTensorRTDetector::infer(const TensorInput& input,
                                 std::vector<Detection>& detections) {
    detections.clear();
    input_element_count_ = input.elementCount();

    if (input.batch != 1 || input.channels != 3 || input.height <= 0 || input.width <= 0 ||
        input.data.empty()) {
        std::cerr << "YoloTensorRTDetector inference failed: invalid tensor input\n";
        return false;
    }

#if SVSS_ENABLE_TENSORRT
    if (!context_) {
        std::cerr << "YoloTensorRTDetector inference failed: engine is not loaded\n";
        return false;
    }

    if (input_binding_index_ < 0 || output_binding_index_ < 0 ||
        input_binding_index_ >= static_cast<int>(device_buffers_.size()) ||
        output_binding_index_ >= static_cast<int>(device_buffers_.size())) {
        std::cerr << "YoloTensorRTDetector inference failed: bindings are not initialized\n";
        return false;
    }

    const BindingInfo& input_binding = bindings_[static_cast<std::size_t>(input_binding_index_)];
    if (input.elementCount() != input_binding.element_count) {
        std::cerr << "YoloTensorRTDetector inference failed: input element mismatch, expected "
                  << input_binding.element_count << ", got " << input.elementCount() << '\n';
        return false;
    }

    const DeviceBuffer& input_buffer =
        device_buffers_[static_cast<std::size_t>(input_binding_index_)];
    const DeviceBuffer& output_buffer =
        device_buffers_[static_cast<std::size_t>(output_binding_index_)];

    if (!checkCuda(cudaMemcpyAsync(input_buffer.data,
                                   input.data.data(),
                                   input_buffer.bytes,
                                   cudaMemcpyHostToDevice,
                                   static_cast<cudaStream_t>(cuda_stream_)),
                   "input copy")) {
        return false;
    }

#if NV_TENSORRT_MAJOR >= 10
    for (const BindingInfo& binding : bindings_) {
        const int index = static_cast<int>(&binding - bindings_.data());
        if (!context_->setTensorAddress(binding.name.c_str(), device_buffers_[index].data)) {
            std::cerr << "YoloTensorRTDetector inference failed: cannot set tensor address for "
                      << binding.name << '\n';
            return false;
        }
    }
    if (!context_->enqueueV3(static_cast<cudaStream_t>(cuda_stream_))) {
        std::cerr << "YoloTensorRTDetector inference failed: enqueueV3 failed\n";
        return false;
    }
#else
    if (!context_->enqueueV2(binding_ptrs_.data(), static_cast<cudaStream_t>(cuda_stream_), nullptr)) {
        std::cerr << "YoloTensorRTDetector inference failed: enqueueV2 failed\n";
        return false;
    }
#endif

    output_host_.assign(output_buffer.bytes / sizeof(float), 0.0F);
    if (!checkCuda(cudaMemcpyAsync(output_host_.data(),
                                   output_buffer.data,
                                   output_buffer.bytes,
                                   cudaMemcpyDeviceToHost,
                                   static_cast<cudaStream_t>(cuda_stream_)),
                   "output copy")) {
        return false;
    }
    if (!checkCuda(cudaStreamSynchronize(static_cast<cudaStream_t>(cuda_stream_)),
                   "stream synchronize")) {
        return false;
    }

    if (!postprocessYoloV8(input, detections)) {
        return false;
    }

    std::cout << "YoloTensorRTDetector inference executed: output_elements="
              << output_host_.size() << ", detections=" << detections.size() << '\n';
    return true;
#else
    return loaded();
#endif
}

bool YoloTensorRTDetector::loaded() const {
#if SVSS_ENABLE_TENSORRT
    return runtime_ != nullptr && engine_ != nullptr && context_ != nullptr;
#else
    return !engine_path_.empty();
#endif
}

void YoloTensorRTDetector::setThresholds(float confidence_threshold, float nms_threshold) {
    confidence_threshold_ = std::clamp(confidence_threshold, 0.0F, 1.0F);
    nms_threshold_ = std::clamp(nms_threshold, 0.0F, 1.0F);
}

bool YoloTensorRTDetector::initializeBindings() {
#if SVSS_ENABLE_TENSORRT
    releaseDeviceBuffers();
    bindings_.clear();
    input_binding_index_ = -1;
    output_binding_index_ = -1;

    if (!engine_ || !context_) {
        return false;
    }

#if NV_TENSORRT_MAJOR >= 10
    const int tensor_count = engine_->getNbIOTensors();
#else
    const int tensor_count = engine_->getNbBindings();
#endif
    if (tensor_count <= 0) {
        std::cerr << "YoloTensorRTDetector failed: engine has no I/O tensors\n";
        return false;
    }

    bindings_.reserve(static_cast<std::size_t>(tensor_count));
    device_buffers_.resize(static_cast<std::size_t>(tensor_count));
    binding_ptrs_.assign(static_cast<std::size_t>(tensor_count), nullptr);

    std::cout << "YoloTensorRTDetector engine I/O tensors:\n";
    for (int i = 0; i < tensor_count; ++i) {
#if NV_TENSORRT_MAJOR >= 10
        const char* name = engine_->getIOTensorName(i);
        const nvinfer1::TensorIOMode mode = engine_->getTensorIOMode(name);
        const bool is_input = mode == nvinfer1::TensorIOMode::kINPUT;
        nvinfer1::Dims dims = engine_->getTensorShape(name);
        const nvinfer1::DataType dtype = engine_->getTensorDataType(name);
        if (is_input) {
            const nvinfer1::Dims input_dims = dims;
            if (!context_->setInputShape(name, input_dims)) {
                std::cerr << "YoloTensorRTDetector failed: cannot set input shape for "
                          << name << '\n';
                return false;
            }
            dims = context_->getTensorShape(name);
        }
#else
        const char* name = engine_->getBindingName(i);
        const bool is_input = engine_->bindingIsInput(i);
        nvinfer1::Dims dims = engine_->getBindingDimensions(i);
        const nvinfer1::DataType dtype = engine_->getBindingDataType(i);
        if (is_input && engine_->isShapeBinding(i)) {
            std::cerr << "YoloTensorRTDetector failed: shape bindings are not supported yet\n";
            return false;
        }
#endif
        BindingInfo binding;
        binding.name = name != nullptr ? name : "";
        binding.is_input = is_input;
        binding.shape = toVector(dims);
        binding.element_count = elementCount(binding.shape);
        binding.data_type = static_cast<int>(dtype);
        const std::size_t dtype_size = dataTypeSize(dtype);
        binding.byte_size = binding.element_count * dtype_size;

        if (binding.name.empty() || binding.element_count == 0 || binding.byte_size == 0) {
            std::cerr << "YoloTensorRTDetector failed: unsupported tensor metadata at index "
                      << i << ", name=" << binding.name
                      << ", shape=" << dimsToString(binding.shape)
                      << ", dtype=" << dataTypeName(dtype) << '\n';
            return false;
        }
        if (binding.is_input && dtype != nvinfer1::DataType::kFLOAT) {
            std::cerr << "YoloTensorRTDetector failed: expected float32 input tensor, got "
                      << dataTypeName(dtype) << '\n';
            return false;
        }
        if (!binding.is_input && dtype != nvinfer1::DataType::kFLOAT) {
            std::cerr << "YoloTensorRTDetector failed: expected float32 output tensor for initial "
                      << "postprocess path, got " << dataTypeName(dtype) << '\n';
            return false;
        }

        std::cout << "  [" << i << "] " << (binding.is_input ? "input" : "output")
                  << " name=" << binding.name
                  << " shape=" << dimsToString(binding.shape)
                  << " dtype=" << dataTypeName(dtype)
                  << " bytes=" << binding.byte_size << '\n';

        if (binding.is_input) {
            if (input_binding_index_ != -1) {
                std::cerr << "YoloTensorRTDetector failed: multiple input tensors are not supported yet\n";
                return false;
            }
            input_binding_index_ = i;
        } else {
            if (output_binding_index_ != -1) {
                std::cerr << "YoloTensorRTDetector failed: multiple output tensors are not supported yet\n";
                return false;
            }
            output_binding_index_ = i;
        }

        bindings_.push_back(binding);
    }

    if (input_binding_index_ < 0 || output_binding_index_ < 0) {
        std::cerr << "YoloTensorRTDetector failed: expected one input and one output tensor\n";
        return false;
    }

    for (std::size_t i = 0; i < bindings_.size(); ++i) {
        if (!allocateDeviceBuffer(device_buffers_[i], bindings_[i].byte_size)) {
            return false;
        }
        binding_ptrs_[i] = device_buffers_[i].data;
    }

    cudaStream_t stream = nullptr;
    if (!checkCuda(cudaStreamCreate(&stream), "stream create")) {
        return false;
    }
    cuda_stream_ = stream;
    return true;
#else
    return true;
#endif
}

void YoloTensorRTDetector::releaseDeviceBuffers() {
#if SVSS_ENABLE_TENSORRT
    if (cuda_stream_ != nullptr) {
        cudaStreamDestroy(static_cast<cudaStream_t>(cuda_stream_));
        cuda_stream_ = nullptr;
    }
    for (DeviceBuffer& buffer : device_buffers_) {
        if (buffer.data != nullptr) {
            cudaFree(buffer.data);
            buffer.data = nullptr;
            buffer.bytes = 0;
        }
    }
#endif
    device_buffers_.clear();
    binding_ptrs_.clear();
    output_host_.clear();
}

bool YoloTensorRTDetector::allocateDeviceBuffer(DeviceBuffer& buffer, std::size_t bytes) {
#if SVSS_ENABLE_TENSORRT
    if (bytes == 0) {
        return false;
    }
    void* device_ptr = nullptr;
    if (!checkCuda(cudaMalloc(&device_ptr, bytes), "buffer allocation")) {
        return false;
    }
    buffer.data = device_ptr;
    buffer.bytes = bytes;
    return true;
#else
    (void)buffer;
    (void)bytes;
    return true;
#endif
}

bool YoloTensorRTDetector::postprocessYoloV8(const TensorInput& input,
                                             std::vector<Detection>& detections) const {
    detections.clear();

#if SVSS_ENABLE_TENSORRT
    if (output_binding_index_ < 0 ||
        output_binding_index_ >= static_cast<int>(bindings_.size()) ||
        input.source_width <= 0 || input.source_height <= 0 ||
        input.letterbox.scale <= 0.0F) {
        std::cerr << "YoloTensorRTDetector postprocess failed: invalid metadata\n";
        return false;
    }

    const BindingInfo& output_binding = bindings_[static_cast<std::size_t>(output_binding_index_)];
    if (output_binding.shape.size() != 3 || output_binding.shape[0] != 1 ||
        output_binding.shape[1] != 84 || output_binding.shape[2] <= 0) {
        std::cerr << "YoloTensorRTDetector postprocess failed: expected [1x84xN] output, got "
                  << dimsToString(output_binding.shape) << '\n';
        return false;
    }

    const int class_count = 80;
    const int box_value_count = 4;
    const int proposal_count = static_cast<int>(output_binding.shape[2]);
    const std::size_t expected_elements =
        static_cast<std::size_t>(output_binding.shape[0]) *
        static_cast<std::size_t>(output_binding.shape[1]) *
        static_cast<std::size_t>(output_binding.shape[2]);
    if (output_host_.size() != expected_elements) {
        std::cerr << "YoloTensorRTDetector postprocess failed: output size mismatch, expected "
                  << expected_elements << ", got " << output_host_.size() << '\n';
        return false;
    }

    std::vector<Detection> candidates;
    candidates.reserve(static_cast<std::size_t>(proposal_count));
    for (int i = 0; i < proposal_count; ++i) {
        float best_score = 0.0F;
        int best_class = -1;
        for (int class_id = 0; class_id < class_count; ++class_id) {
            const float score =
                output_host_[static_cast<std::size_t>(box_value_count + class_id) *
                             proposal_count + i];
            if (score > best_score) {
                best_score = score;
                best_class = class_id;
            }
        }

        if (best_score < confidence_threshold_ || best_class < 0) {
            continue;
        }

        const float cx = output_host_[static_cast<std::size_t>(0) * proposal_count + i];
        const float cy = output_host_[static_cast<std::size_t>(1) * proposal_count + i];
        const float w = output_host_[static_cast<std::size_t>(2) * proposal_count + i];
        const float h = output_host_[static_cast<std::size_t>(3) * proposal_count + i];

        const float model_x1 = cx - w * 0.5F;
        const float model_y1 = cy - h * 0.5F;
        const float model_x2 = cx + w * 0.5F;
        const float model_y2 = cy + h * 0.5F;

        Detection detection;
        detection.class_id = best_class;
        detection.class_name = kCocoClassNames[static_cast<std::size_t>(best_class)];
        detection.confidence = best_score;
        detection.x1 = std::clamp((model_x1 - input.letterbox.pad_x) / input.letterbox.scale,
                                  0.0F,
                                  static_cast<float>(input.source_width - 1));
        detection.y1 = std::clamp((model_y1 - input.letterbox.pad_y) / input.letterbox.scale,
                                  0.0F,
                                  static_cast<float>(input.source_height - 1));
        detection.x2 = std::clamp((model_x2 - input.letterbox.pad_x) / input.letterbox.scale,
                                  0.0F,
                                  static_cast<float>(input.source_width - 1));
        detection.y2 = std::clamp((model_y2 - input.letterbox.pad_y) / input.letterbox.scale,
                                  0.0F,
                                  static_cast<float>(input.source_height - 1));

        if (detection.x2 <= detection.x1 || detection.y2 <= detection.y1) {
            continue;
        }
        candidates.push_back(detection);
    }

    std::sort(candidates.begin(), candidates.end(), [](const Detection& left, const Detection& right) {
        return left.confidence > right.confidence;
    });

    std::vector<bool> suppressed(candidates.size(), false);
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (suppressed[i]) {
            continue;
        }
        detections.push_back(candidates[i]);
        for (std::size_t j = i + 1; j < candidates.size(); ++j) {
            if (suppressed[j] || candidates[i].class_id != candidates[j].class_id) {
                continue;
            }
            if (intersectionOverUnion(candidates[i], candidates[j]) > nms_threshold_) {
                suppressed[j] = true;
            }
        }
    }

    return true;
#else
    (void)input;
    return true;
#endif
}

}  // namespace svss
