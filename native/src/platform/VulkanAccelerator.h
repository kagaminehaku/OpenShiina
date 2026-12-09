// The GPU mode on Vulkan (PCs; phones later): the kernels of the Switch's DekoAccelerator as Vulkan
// compute shaders (SPIR-V files made from player/compute and player/shaders, their parameters as push
// constants). Each binding is a buffer on the device; the CPU fills a buffer it can write and the run
// copies it over, and the output comes back the same way. On a GPU that shares the CPU's memory (an
// integrated one) the buffers are the CPU's and nothing is copied. vulkan-1 is opened when the
// accelerator is made: without it there is none.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "scripting/ScnAccelerator.h"

namespace openshiina::platform {

class VulkanAccelerator : public scripting::IScnAccelerator
{
public:
    /// The devices' names, in the order Create counts them (empty without Vulkan).
    static std::vector<std::string> Devices();
    /// The accelerator on device `device` (-1: an integrated GPU, else a discrete one, else the first), its kernels the
    /// SPIR-V put in the program (Shader), or read from shaderFolder/<name>.spv when one is given (to
    /// try a shader); inPlace: the scripts' memory read and written where it is when the device can
    /// (VK_EXT_external_memory_host), not copied. Null with the reason in error.
    static std::unique_ptr<VulkanAccelerator> Create(const std::string& shaderFolder, int device, bool inPlace, std::string& error);

    /// A kernel's SPIR-V as the program has it (player/vulkan, made into VulkanShaders.cpp by CMake).
    static bool Shader(const std::string& name, const uint32_t*& code, size_t& bytes);

    ~VulkanAccelerator() override;
    std::string Name() const override;
    scripting::IScnGpuKernel* Kernel(const std::string& name) override;
    void Forget(uint8_t* from, int64_t bytes) override;

    /// Each kernel's runs so far: ms on the device copying in, in the shader, copying out (its
    /// timestamps), and from the commands sent to the CPU going on.
    std::vector<std::string> Report() const;

    struct State;

private:
    explicit VulkanAccelerator(std::unique_ptr<State> state);
    std::unique_ptr<State> m_state;
};

} // namespace openshiina::platform
