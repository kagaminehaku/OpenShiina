// VulkanAccelerator.h: Vulkan 1.1 compute, the functions loaded from vulkan-1 at run time (no import
// library). One queue, one command buffer: each run is recorded, sent and waited for (the routines
// need their bytes back before they go on).
#include "platform/VulkanAccelerator.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <map>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace openshiina::platform {

namespace {

constexpr int Bindings = 4;

/// A Vulkan structure of that type, everything else 0.
template <typename T> T Info(VkStructureType type)
{
    T info{};
    info.sType = type;
    return info;
}
constexpr uint32_t PushBytes = 128;

#define VK_GLOBAL(X) X(vkCreateInstance) X(vkEnumerateInstanceVersion)
#define VK_INSTANCE(X)                                                                                                                                         \
    X(vkDestroyInstance)                                                                                                                                       \
    X(vkEnumeratePhysicalDevices)                                                                                                                              \
    X(vkGetPhysicalDeviceProperties)                                                                                                                           \
    X(vkGetPhysicalDeviceQueueFamilyProperties)                                                                                                                \
    X(vkGetPhysicalDeviceMemoryProperties)                                                                                                                     \
    X(vkCreateDevice)                                                                                                                                          \
    X(vkEnumerateDeviceExtensionProperties)                                                                                                                    \
    X(vkGetPhysicalDeviceProperties2)                                                                                                                          \
    X(vkGetDeviceProcAddr)
#define VK_DEVICE(X)                                                                                                                                           \
    X(vkDestroyDevice)                                                                                                                                         \
    X(vkDeviceWaitIdle)                                                                                                                                        \
    X(vkGetDeviceQueue)                                                                                                                                        \
    X(vkCreateCommandPool)                                                                                                                                     \
    X(vkDestroyCommandPool)                                                                                                                                    \
    X(vkAllocateCommandBuffers)                                                                                                                                \
    X(vkCreateFence)                                                                                                                                           \
    X(vkDestroyFence)                                                                                                                                          \
    X(vkResetFences)                                                                                                                                           \
    X(vkWaitForFences)                                                                                                                                         \
    X(vkCreateBuffer)                                                                                                                                          \
    X(vkDestroyBuffer)                                                                                                                                         \
    X(vkGetBufferMemoryRequirements)                                                                                                                           \
    X(vkAllocateMemory)                                                                                                                                        \
    X(vkFreeMemory)                                                                                                                                            \
    X(vkBindBufferMemory)                                                                                                                                      \
    X(vkMapMemory)                                                                                                                                             \
    X(vkCreateShaderModule)                                                                                                                                    \
    X(vkDestroyShaderModule)                                                                                                                                   \
    X(vkCreateDescriptorSetLayout)                                                                                                                             \
    X(vkDestroyDescriptorSetLayout)                                                                                                                            \
    X(vkCreatePipelineLayout)                                                                                                                                  \
    X(vkDestroyPipelineLayout)                                                                                                                                 \
    X(vkCreateComputePipelines)                                                                                                                                \
    X(vkDestroyPipeline)                                                                                                                                       \
    X(vkCreateDescriptorPool)                                                                                                                                  \
    X(vkDestroyDescriptorPool)                                                                                                                                 \
    X(vkAllocateDescriptorSets)                                                                                                                                \
    X(vkUpdateDescriptorSets)                                                                                                                                  \
    X(vkCreateQueryPool)                                                                                                                                       \
    X(vkDestroyQueryPool)                                                                                                                                      \
    X(vkGetQueryPoolResults)                                                                                                                                   \
    X(vkBeginCommandBuffer)                                                                                                                                    \
    X(vkEndCommandBuffer)                                                                                                                                      \
    X(vkResetCommandBuffer)                                                                                                                                    \
    X(vkQueueSubmit)                                                                                                                                           \
    X(vkCmdBindPipeline)                                                                                                                                       \
    X(vkCmdBindDescriptorSets)                                                                                                                                 \
    X(vkCmdPushConstants)                                                                                                                                      \
    X(vkCmdDispatch)                                                                                                                                           \
    X(vkCmdCopyBuffer)                                                                                                                                         \
    X(vkCmdPipelineBarrier)                                                                                                                                    \
    X(vkCmdResetQueryPool)                                                                                                                                     \
    X(vkCmdWriteTimestamp)                                                                                                                                     \
    X(vkGetMemoryHostPointerPropertiesEXT)

#define VK_DECLARE(name) PFN_##name name = nullptr;

struct Api
{
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
    VK_GLOBAL(VK_DECLARE)
    VK_INSTANCE(VK_DECLARE)
    VK_DEVICE(VK_DECLARE)
};

void* OpenLibrary()
{
#ifdef _WIN32
    return reinterpret_cast<void*>(LoadLibraryA("vulkan-1.dll"));
#elif defined(__APPLE__)
    return dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
#else
    void* library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    return library ? library : dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
#endif
}

PFN_vkGetInstanceProcAddr EntryPoint(void* library)
{
#ifdef _WIN32
    return reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), "vkGetInstanceProcAddr")));
#else
    return reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
#endif
}

/// vulkan-1 and an instance, shared by Devices and Create.
bool OpenInstance(Api& vk, VkInstance& instance, std::string& error)
{
    static void* library = OpenLibrary();
    if (!library || !(vk.vkGetInstanceProcAddr = EntryPoint(library)))
    {
        error = "no Vulkan library";
        return false;
    }
#define VK_LOAD_GLOBAL(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetInstanceProcAddr(nullptr, #name));
    VK_GLOBAL(VK_LOAD_GLOBAL)
    if (!vk.vkCreateInstance)
    {
        error = "no vkCreateInstance";
        return false;
    }
    VkApplicationInfo app = Info<VkApplicationInfo>(VK_STRUCTURE_TYPE_APPLICATION_INFO);
    app.pApplicationName = "OpenShiina";
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo info = Info<VkInstanceCreateInfo>(VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO);
    info.pApplicationInfo = &app;
    if (VkResult r = vk.vkCreateInstance(&info, nullptr, &instance); r != VK_SUCCESS)
    {
        error = std::format("vkCreateInstance failed ({})", int(r));
        return false;
    }
#define VK_LOAD_INSTANCE(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetInstanceProcAddr(instance, #name));
    VK_INSTANCE(VK_LOAD_INSTANCE)
    return true;
}

std::vector<VkPhysicalDevice> PhysicalDevices(const Api& vk, VkInstance instance)
{
    uint32_t count = 0;
    vk.vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vk.vkEnumeratePhysicalDevices(instance, &count, devices.data());
    devices.resize(count);
    return devices;
}

double Ms(std::chrono::steady_clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

} // namespace

struct VulkanAccelerator::State
{
    Api vk;
    VkInstance Instance = VK_NULL_HANDLE;
    VkPhysicalDevice Physical = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties Properties{};
    VkPhysicalDeviceMemoryProperties Memory{};
    VkDevice Device = VK_NULL_HANDLE;
    VkQueue Queue = VK_NULL_HANDLE;
    VkCommandPool Pool = VK_NULL_HANDLE;
    VkCommandBuffer Commands = VK_NULL_HANDLE;
    VkFence Fence = VK_NULL_HANDLE;
    VkQueryPool Timestamps = VK_NULL_HANDLE;
    VkDescriptorPool Descriptors = VK_NULL_HANDLE;
    VkDescriptorSetLayout SetLayout = VK_NULL_HANDLE;
    VkPipelineLayout PipelineLayout = VK_NULL_HANDLE;
    bool Shared = false; // an integrated GPU: the CPU's buffers are the GPU's
    std::string ShaderFolder;
    // Memory types: on the device; for the CPU to write; for the CPU to read
    uint32_t DeviceType = UINT32_MAX, UploadType = UINT32_MAX, ReadbackType = UINT32_MAX;
    // VK_EXT_external_memory_host: the scripts' memory itself as buffers (Memory), imported a whole
    // part at a time (the start, the size and alignment of its pages)
    bool HostMemory = false;
    VkDeviceSize HostAlignment = 4096;
    struct Imported
    {
        VkBuffer Handle = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        int64_t Bytes = 0;
    };
    std::map<uint8_t*, Imported> Imports;

    /// The buffer on [region, region + bytes) of the CPU's memory, imported once.
    const Imported* Import(uint8_t* region, int64_t bytes)
    {
        for (auto& [start, import] : Imports)
            if (start <= region && region + bytes <= start + import.Bytes)
                return &import;
        if ((uintptr_t(region) % HostAlignment) != 0 || (uint64_t(bytes) % HostAlignment) != 0)
            return nullptr;
        auto pointerInfo = Info<VkMemoryHostPointerPropertiesEXT>(VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT);
        if (vk.vkGetMemoryHostPointerPropertiesEXT(Device, VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT, region, &pointerInfo) != VK_SUCCESS)
            return nullptr;
        auto external = Info<VkExternalMemoryBufferCreateInfo>(VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO);
        external.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
        auto info = Info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
        info.pNext = &external;
        info.size = VkDeviceSize(bytes);
        info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        Imported import;
        import.Bytes = bytes;
        if (vk.vkCreateBuffer(Device, &info, nullptr, &import.Handle) != VK_SUCCESS)
            return nullptr;
        VkMemoryRequirements needs;
        vk.vkGetBufferMemoryRequirements(Device, import.Handle, &needs);
        uint32_t types = needs.memoryTypeBits & pointerInfo.memoryTypeBits, type = 0;
        while (types && !(types & 1u))
            types >>= 1, type++;
        auto pointer = Info<VkImportMemoryHostPointerInfoEXT>(VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT);
        pointer.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
        pointer.pHostPointer = region;
        auto allocate = Info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        allocate.pNext = &pointer;
        allocate.allocationSize = VkDeviceSize(bytes);
        allocate.memoryTypeIndex = type;
        if (!types || vk.vkAllocateMemory(Device, &allocate, nullptr, &import.Memory) != VK_SUCCESS)
        {
            vk.vkDestroyBuffer(Device, import.Handle, nullptr);
            return nullptr;
        }
        vk.vkBindBufferMemory(Device, import.Handle, import.Memory, 0);
        return &(Imports[region] = import);
    }

    /// [from, from + bytes) goes back to the system: the imports on it go first.
    void Forget(uint8_t* from, int64_t bytes)
    {
        for (auto it = Imports.begin(); it != Imports.end();)
            if (it->first < from + bytes && from < it->first + it->second.Bytes)
            {
                vk.vkDeviceWaitIdle(Device);
                vk.vkDestroyBuffer(Device, it->second.Handle, nullptr);
                vk.vkFreeMemory(Device, it->second.Memory, nullptr);
                it = Imports.erase(it);
            }
            else
                ++it;
    }

    struct Buffer
    {
        VkBuffer Handle = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        uint8_t* Mapped = nullptr;
        int64_t Capacity = 0;
    };
    Buffer Dummy;

    bool Make(Buffer& buffer, int64_t bytes, uint32_t type, VkBufferUsageFlags usage)
    {
        VkBufferCreateInfo info = Info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
        info.size = VkDeviceSize(bytes);
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vk.vkCreateBuffer(Device, &info, nullptr, &buffer.Handle) != VK_SUCCESS)
            return false;
        VkMemoryRequirements needs;
        vk.vkGetBufferMemoryRequirements(Device, buffer.Handle, &needs);
        if (!(needs.memoryTypeBits & (1u << type)))
            return false;
        VkMemoryAllocateInfo allocate = Info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        allocate.allocationSize = needs.size;
        allocate.memoryTypeIndex = type;
        if (vk.vkAllocateMemory(Device, &allocate, nullptr, &buffer.Memory) != VK_SUCCESS)
            return false;
        vk.vkBindBufferMemory(Device, buffer.Handle, buffer.Memory, 0);
        if (Memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
        {
            void* p = nullptr;
            if (vk.vkMapMemory(Device, buffer.Memory, 0, VK_WHOLE_SIZE, 0, &p) != VK_SUCCESS)
                return false;
            buffer.Mapped = static_cast<uint8_t*>(p);
        }
        buffer.Capacity = bytes;
        return true;
    }

    void Free(Buffer& buffer)
    {
        if (buffer.Handle)
            vk.vkDestroyBuffer(Device, buffer.Handle, nullptr);
        if (buffer.Memory)
            vk.vkFreeMemory(Device, buffer.Memory, nullptr);
        buffer = {};
    }

    uint32_t FindType(VkMemoryPropertyFlags want, VkMemoryPropertyFlags rather = 0) const
    {
        uint32_t found = UINT32_MAX;
        for (uint32_t i = 0; i < Memory.memoryTypeCount; i++)
        {
            VkMemoryPropertyFlags flags = Memory.memoryTypes[i].propertyFlags;
            if ((flags & want) != want)
                continue;
            if ((flags & rather) == rather)
                return i;
            if (found == UINT32_MAX)
                found = i;
        }
        return found;
    }

    struct Totals
    {
        int64_t Runs = 0;
        double In = 0, Shader = 0, Out = 0, Wall = 0;
    };
    std::map<std::string, Totals> Times;
};

namespace {

class VulkanKernel : public scripting::IScnGpuKernel
{
public:
    VulkanKernel(VulkanAccelerator::State& s, std::string name) : m_s(s), m_name(std::move(name)) {}

    ~VulkanKernel() override
    {
        auto& vk = m_s.vk;
        for (auto& slot : m_slots)
        {
            m_s.Free(slot.OnDevice);
            m_s.Free(slot.OnCpu);
        }
        if (m_pipeline)
            vk.vkDestroyPipeline(m_s.Device, m_pipeline, nullptr);
    }

    bool Load(std::string& error)
    {
        auto& vk = m_s.vk;
        // the program's own SPIR-V, or a folder's (a shader being tried)
        std::vector<uint32_t> read;
        const uint32_t* words = nullptr;
        size_t bytes = 0;
        if (m_s.ShaderFolder.empty())
        {
            if (!VulkanAccelerator::Shader(m_name, words, bytes))
            {
                error = m_name + ": no such kernel";
                return false;
            }
        }
        else
        {
            std::ifstream file(m_s.ShaderFolder + "/" + m_name + ".spv", std::ios::binary);
            std::vector<char> code((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            if (code.empty() || code.size() % 4 != 0)
            {
                error = m_name + ".spv missing";
                return false;
            }
            read.resize(code.size() / 4);
            std::memcpy(read.data(), code.data(), code.size());
            words = read.data();
            bytes = code.size();
        }
        VkShaderModuleCreateInfo module = Info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
        module.codeSize = bytes;
        module.pCode = words;
        VkShaderModule shader = VK_NULL_HANDLE;
        if (vk.vkCreateShaderModule(m_s.Device, &module, nullptr, &shader) != VK_SUCCESS)
        {
            error = m_name + ": vkCreateShaderModule failed";
            return false;
        }
        VkComputePipelineCreateInfo info = Info<VkComputePipelineCreateInfo>(VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO);
        info.stage = Info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
        info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        info.stage.module = shader;
        info.stage.pName = "main";
        info.layout = m_s.PipelineLayout;
        VkResult r = vk.vkCreateComputePipelines(m_s.Device, VK_NULL_HANDLE, 1, &info, nullptr, &m_pipeline);
        vk.vkDestroyShaderModule(m_s.Device, shader, nullptr);
        if (r != VK_SUCCESS)
        {
            error = std::format("{}: vkCreateComputePipelines failed ({})", m_name, int(r));
            return false;
        }
        VkDescriptorSetAllocateInfo allocate = Info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
        allocate.descriptorPool = m_s.Descriptors;
        allocate.descriptorSetCount = 1;
        allocate.pSetLayouts = &m_s.SetLayout;
        if (vk.vkAllocateDescriptorSets(m_s.Device, &allocate, &m_set) != VK_SUCCESS)
        {
            error = m_name + ": no descriptor set";
            return false;
        }
        return true;
    }

    uint8_t* Input(int binding, int64_t bytes) override { return Slot(binding, bytes, false); }
    uint8_t* Output(int binding, int64_t bytes) override { return Slot(binding, bytes, true); }

    bool Memory(int binding, uint8_t* region, int64_t regionBytes, uint8_t* at, int64_t bytes, bool output, uint32_t& offset) override
    {
        if (!m_s.HostMemory || binding < 0 || binding >= Bindings)
            return false;
        const auto* import = m_s.Import(region, regionBytes);
        if (!import)
            return false;
        // (the buffer starts at the import's start, which holds region)
        uint8_t* start = nullptr;
        for (auto& [s, i] : m_s.Imports)
            if (&i == import)
                start = s;
        if (at - start + bytes > import->Bytes || uint64_t(at - start) > UINT32_MAX)
            return false;
        Binding& slot = m_slots[binding];
        slot.Imported = import->Handle;
        slot.Used = 0;
        slot.IsOutput = output;
        offset = uint32_t(at - start);
        return true;
    }

    RunTimes LastRun() const override { return m_last; }

    bool Run(const void* parameters, size_t size, int groupsX, int groupsY) override
    {
        auto& vk = m_s.vk;
        auto& s = m_s;
        if (size > PushBytes || groupsX <= 0 || groupsY <= 0)
            return Done(false);
        // Each binding: the buffer this run gave it, else the last one, else a small empty one
        VkDescriptorBufferInfo buffers[Bindings];
        VkWriteDescriptorSet writes[Bindings];
        for (int b = 0; b < Bindings; b++)
        {
            const Binding& slot = m_slots[b];
            const auto& onGpu = s.Shared ? slot.OnCpu : slot.OnDevice;
            buffers[b] = {slot.Imported ? slot.Imported : onGpu.Handle ? onGpu.Handle : s.Dummy.Handle, 0, VK_WHOLE_SIZE};
            writes[b] = Info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[b].dstSet = m_set;
            writes[b].dstBinding = uint32_t(b);
            writes[b].descriptorCount = 1;
            writes[b].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[b].pBufferInfo = &buffers[b];
        }
        vk.vkUpdateDescriptorSets(s.Device, Bindings, writes, 0, nullptr);

        VkCommandBuffer cb = s.Commands;
        vk.vkResetCommandBuffer(cb, 0);
        VkCommandBufferBeginInfo begin = Info<VkCommandBufferBeginInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO);
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vk.vkBeginCommandBuffer(cb, &begin);
        bool stamps = s.Timestamps != VK_NULL_HANDLE;
        if (stamps)
        {
            vk.vkCmdResetQueryPool(cb, s.Timestamps, 0, 4);
            vk.vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s.Timestamps, 0);
        }
        auto barrier = [&](VkAccessFlags from, VkAccessFlags to, VkPipelineStageFlags fromStage, VkPipelineStageFlags toStage) {
            VkMemoryBarrier memory = Info<VkMemoryBarrier>(VK_STRUCTURE_TYPE_MEMORY_BARRIER);
            memory.srcAccessMask = from;
            memory.dstAccessMask = to;
            vk.vkCmdPipelineBarrier(cb, fromStage, toStage, 0, 1, &memory, 0, nullptr, 0, nullptr);
        };
        if (!s.Shared)
        {
            for (auto& slot : m_slots)
                if (slot.Used > 0 && !slot.IsOutput)
                {
                    VkBufferCopy copy{0, 0, VkDeviceSize(slot.Used)};
                    vk.vkCmdCopyBuffer(cb, slot.OnCpu.Handle, slot.OnDevice.Handle, 1, &copy);
                }
            barrier(VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_HOST_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        }
        else
            barrier(VK_ACCESS_HOST_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        if (stamps)
            vk.vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s.Timestamps, 1);
        vk.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipeline);
        vk.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, s.PipelineLayout, 0, 1, &m_set, 0, nullptr);
        uint8_t push[PushBytes] = {};
        std::memcpy(push, parameters, size);
        vk.vkCmdPushConstants(cb, s.PipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, PushBytes, push);
        vk.vkCmdDispatch(cb, uint32_t(groupsX), uint32_t(groupsY), 1);
        if (stamps)
            vk.vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s.Timestamps, 2);
        if (!s.Shared)
        {
            barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
            for (auto& slot : m_slots)
                if (slot.Used > 0 && slot.IsOutput)
                {
                    VkBufferCopy copy{0, 0, VkDeviceSize(slot.Used)};
                    vk.vkCmdCopyBuffer(cb, slot.OnDevice.Handle, slot.OnCpu.Handle, 1, &copy);
                }
            barrier(VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
        }
        else
            barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
        if (stamps)
            vk.vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s.Timestamps, 3);
        vk.vkEndCommandBuffer(cb);

        auto sent = std::chrono::steady_clock::now();
        vk.vkResetFences(s.Device, 1, &s.Fence);
        VkSubmitInfo submit = Info<VkSubmitInfo>(VK_STRUCTURE_TYPE_SUBMIT_INFO);
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &cb;
        if (vk.vkQueueSubmit(s.Queue, 1, &submit, s.Fence) != VK_SUCCESS)
            return Done(false);
        if (vk.vkWaitForFences(s.Device, 1, &s.Fence, VK_TRUE, 10'000'000'000ull) != VK_SUCCESS)
            return Done(false);
        double wall = Ms(std::chrono::steady_clock::now() - sent);
        m_last = {};
        m_last.Gpu = wall;
        auto& totals = s.Times[m_name];
        totals.Runs++;
        totals.Wall += wall;
        if (stamps)
        {
            uint64_t t[4] = {};
            if (vk.vkGetQueryPoolResults(s.Device, s.Timestamps, 0, 4, sizeof t, t, sizeof t[0], VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
            {
                double period = double(s.Properties.limits.timestampPeriod) / 1e6;
                m_last.Queued = double(t[1] - t[0]) * period;
                m_last.Shader = double(t[2] - t[1]) * period;
                m_last.Woken = double(t[3] - t[2]) * period;
                totals.In += m_last.Queued;
                totals.Shader += m_last.Shader;
                totals.Out += m_last.Woken;
            }
        }
        return Done(true);
    }

private:
    struct Binding
    {
        VulkanAccelerator::State::Buffer OnDevice, OnCpu;
        VkBuffer Imported = VK_NULL_HANDLE; // this run: the CPU's memory itself (Memory)
        int64_t Used = 0;
        bool IsOutput = false;
    };

    bool Done(bool ok)
    {
        for (auto& slot : m_slots)
            slot.Used = 0, slot.Imported = VK_NULL_HANDLE;
        return ok;
    }

    uint8_t* Slot(int binding, int64_t bytes, bool output)
    {
        if (binding < 0 || binding >= Bindings || bytes <= 0)
            return nullptr;
        auto& s = m_s;
        Binding& slot = m_slots[binding];
        if (bytes > slot.OnCpu.Capacity || output != slot.IsOutput)
        {
            s.vk.vkDeviceWaitIdle(s.Device);
            s.Free(slot.OnDevice);
            s.Free(slot.OnCpu);
            int64_t capacity = std::max<int64_t>((bytes * 5 / 4 + 0xFFFF) & ~int64_t(0xFFFF), 0x10000);
            VkBufferUsageFlags storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            if (s.Shared)
            {
                if (!s.Make(slot.OnCpu, capacity, output ? s.ReadbackType : s.UploadType, storage))
                    return nullptr;
            }
            else if (!s.Make(slot.OnDevice, capacity, s.DeviceType, storage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT)
                     || !s.Make(slot.OnCpu, capacity, output ? s.ReadbackType : s.UploadType,
                                output ? VK_BUFFER_USAGE_TRANSFER_DST_BIT : VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
                return nullptr;
        }
        slot.IsOutput = output;
        slot.Used = bytes;
        return slot.OnCpu.Mapped;
    }

    VulkanAccelerator::State& m_s;
    std::string m_name;
    VkPipeline m_pipeline = VK_NULL_HANDLE;
    VkDescriptorSet m_set = VK_NULL_HANDLE;
    Binding m_slots[Bindings];
    RunTimes m_last;
};

std::map<VulkanAccelerator::State*, std::map<std::string, std::unique_ptr<VulkanKernel>>> s_kernels;

} // namespace

std::vector<std::string> VulkanAccelerator::Devices()
{
    Api vk;
    VkInstance instance = VK_NULL_HANDLE;
    std::string error;
    std::vector<std::string> names;
    if (!OpenInstance(vk, instance, error))
        return names;
    for (VkPhysicalDevice device : PhysicalDevices(vk, instance))
    {
        VkPhysicalDeviceProperties p;
        vk.vkGetPhysicalDeviceProperties(device, &p);
        names.push_back(std::format("{} ({})", p.deviceName, p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? "integrated"
                                                             : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? "discrete"
                                                                                                                    : "other"));
    }
    vk.vkDestroyInstance(instance, nullptr);
    return names;
}

std::unique_ptr<VulkanAccelerator> VulkanAccelerator::Create(const std::string& shaderFolder, int device, bool inPlace, std::string& error)
{
    auto s = std::make_unique<State>();
    auto& vk = s->vk;
    s->ShaderFolder = shaderFolder;
    if (!OpenInstance(vk, s->Instance, error))
        return nullptr;
    auto devices = PhysicalDevices(vk, s->Instance);
    if (devices.empty())
    {
        error = "no Vulkan device";
        return nullptr;
    }
    if (device < 0)
    {
        // An integrated GPU first (it reads the scripts' memory where it is, no bus between: on a
        // laptop with both, Sorcery Jokers' zoom 1.58 s on the Radeon 660M, 2.26 on the RTX 3050),
        // else a discrete one, else the first
        int discrete = -1, integrated = -1;
        for (size_t i = 0; i < devices.size(); i++)
        {
            VkPhysicalDeviceProperties p;
            vk.vkGetPhysicalDeviceProperties(devices[i], &p);
            if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU && integrated < 0)
                integrated = int(i);
            if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU && discrete < 0)
                discrete = int(i);
        }
        device = integrated >= 0 ? integrated : discrete >= 0 ? discrete : 0;
    }
    if (device >= int(devices.size()))
    {
        error = std::format("no Vulkan device {}", device);
        return nullptr;
    }
    s->Physical = devices[size_t(device)];
    vk.vkGetPhysicalDeviceProperties(s->Physical, &s->Properties);
    vk.vkGetPhysicalDeviceMemoryProperties(s->Physical, &s->Memory);
    s->Shared = s->Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;

    uint32_t families = 0;
    vk.vkGetPhysicalDeviceQueueFamilyProperties(s->Physical, &families, nullptr);
    std::vector<VkQueueFamilyProperties> family(families);
    vk.vkGetPhysicalDeviceQueueFamilyProperties(s->Physical, &families, family.data());
    uint32_t queueFamily = UINT32_MAX;
    for (uint32_t i = 0; i < families; i++)
        if (family[i].queueFlags & VK_QUEUE_COMPUTE_BIT)
        {
            queueFamily = i;
            break;
        }
    if (queueFamily == UINT32_MAX)
    {
        error = "no compute queue";
        return nullptr;
    }
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue = Info<VkDeviceQueueCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO);
    queue.queueFamilyIndex = queueFamily;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkDeviceCreateInfo info = Info<VkDeviceCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO);
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
    uint32_t extensionCount = 0;
    vk.vkEnumerateDeviceExtensionProperties(s->Physical, nullptr, &extensionCount, nullptr);
    std::vector<VkExtensionProperties> extensions(extensionCount);
    vk.vkEnumerateDeviceExtensionProperties(s->Physical, nullptr, &extensionCount, extensions.data());
    const char* hostMemory = VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME;
    for (const auto& extension : extensions)
        if (std::strcmp(extension.extensionName, hostMemory) == 0 && inPlace)
            s->HostMemory = true;
    if (s->HostMemory)
    {
        info.enabledExtensionCount = 1;
        info.ppEnabledExtensionNames = &hostMemory;
        auto host = Info<VkPhysicalDeviceExternalMemoryHostPropertiesEXT>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_MEMORY_HOST_PROPERTIES_EXT);
        auto properties = Info<VkPhysicalDeviceProperties2>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2);
        properties.pNext = &host;
        vk.vkGetPhysicalDeviceProperties2(s->Physical, &properties);
        s->HostAlignment = std::max<VkDeviceSize>(host.minImportedHostPointerAlignment, 1);
    }
    if (vk.vkCreateDevice(s->Physical, &info, nullptr, &s->Device) != VK_SUCCESS)
    {
        error = "vkCreateDevice failed";
        return nullptr;
    }
#define VK_LOAD_DEVICE(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetDeviceProcAddr(s->Device, #name));
    VK_DEVICE(VK_LOAD_DEVICE)
    vk.vkGetDeviceQueue(s->Device, queueFamily, 0, &s->Queue);

    const VkMemoryPropertyFlags visible = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    s->DeviceType = s->FindType(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    s->UploadType = s->FindType(visible, s->Shared ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT : 0);
    s->ReadbackType = s->FindType(visible, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    if (s->DeviceType == UINT32_MAX || s->UploadType == UINT32_MAX || s->ReadbackType == UINT32_MAX)
    {
        error = "no usable memory type";
        return nullptr;
    }

    VkCommandPoolCreateInfo pool = Info<VkCommandPoolCreateInfo>(VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO);
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = queueFamily;
    vk.vkCreateCommandPool(s->Device, &pool, nullptr, &s->Pool);
    VkCommandBufferAllocateInfo commands = Info<VkCommandBufferAllocateInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO);
    commands.commandPool = s->Pool;
    commands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commands.commandBufferCount = 1;
    vk.vkAllocateCommandBuffers(s->Device, &commands, &s->Commands);
    VkFenceCreateInfo fence = Info<VkFenceCreateInfo>(VK_STRUCTURE_TYPE_FENCE_CREATE_INFO);
    vk.vkCreateFence(s->Device, &fence, nullptr, &s->Fence);
    if (family[queueFamily].timestampValidBits > 0)
    {
        VkQueryPoolCreateInfo query = Info<VkQueryPoolCreateInfo>(VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO);
        query.queryType = VK_QUERY_TYPE_TIMESTAMP;
        query.queryCount = 4;
        vk.vkCreateQueryPool(s->Device, &query, nullptr, &s->Timestamps);
    }

    VkDescriptorSetLayoutBinding bindings[Bindings];
    for (int b = 0; b < Bindings; b++)
        bindings[b] = {uint32_t(b), VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo setLayout = Info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
    setLayout.bindingCount = Bindings;
    setLayout.pBindings = bindings;
    vk.vkCreateDescriptorSetLayout(s->Device, &setLayout, nullptr, &s->SetLayout);
    VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT, 0, PushBytes};
    VkPipelineLayoutCreateInfo layout = Info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &s->SetLayout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &push;
    vk.vkCreatePipelineLayout(s->Device, &layout, nullptr, &s->PipelineLayout);
    VkDescriptorPoolSize sizes{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16 * Bindings};
    VkDescriptorPoolCreateInfo descriptors = Info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
    descriptors.maxSets = 16;
    descriptors.poolSizeCount = 1;
    descriptors.pPoolSizes = &sizes;
    vk.vkCreateDescriptorPool(s->Device, &descriptors, nullptr, &s->Descriptors);
    if (!s->Make(s->Dummy, 256, s->Shared ? s->UploadType : s->DeviceType, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT))
    {
        error = "no buffer";
        return nullptr;
    }
    return std::unique_ptr<VulkanAccelerator>(new VulkanAccelerator(std::move(s)));
}

VulkanAccelerator::VulkanAccelerator(std::unique_ptr<State> state) : m_state(std::move(state)) {}

VulkanAccelerator::~VulkanAccelerator()
{
    auto& s = *m_state;
    auto& vk = s.vk;
    if (s.Device)
    {
        vk.vkDeviceWaitIdle(s.Device);
        s_kernels.erase(&s);
        s.Forget(nullptr, INT64_MAX / 2);
        s.Free(s.Dummy);
        vk.vkDestroyDescriptorPool(s.Device, s.Descriptors, nullptr);
        vk.vkDestroyPipelineLayout(s.Device, s.PipelineLayout, nullptr);
        vk.vkDestroyDescriptorSetLayout(s.Device, s.SetLayout, nullptr);
        if (s.Timestamps)
            vk.vkDestroyQueryPool(s.Device, s.Timestamps, nullptr);
        vk.vkDestroyFence(s.Device, s.Fence, nullptr);
        vk.vkDestroyCommandPool(s.Device, s.Pool, nullptr);
        vk.vkDestroyDevice(s.Device, nullptr);
    }
    if (s.Instance)
        vk.vkDestroyInstance(s.Instance, nullptr);
}

std::string VulkanAccelerator::Name() const
{
    return std::format("{} (Vulkan, {}{})", m_state->Properties.deviceName, m_state->Shared ? "memory shared with the CPU" : "copies over the bus",
                       m_state->HostMemory ? ", the scripts' memory in place" : "");
}

void VulkanAccelerator::Forget(uint8_t* from, int64_t bytes) { m_state->Forget(from, bytes); }

scripting::IScnGpuKernel* VulkanAccelerator::Kernel(const std::string& name)
{
    auto& kernels = s_kernels[m_state.get()];
    if (auto it = kernels.find(name); it != kernels.end())
        return it->second.get();
    auto kernel = std::make_unique<VulkanKernel>(*m_state, name);
    std::string error;
    if (!kernel->Load(error))
    {
        std::fprintf(stderr, "[vulkan] %s\n", error.c_str());
        kernel.reset();
    }
    return (kernels[name] = std::move(kernel)).get();
}

std::vector<std::string> VulkanAccelerator::Report() const
{
    std::vector<std::string> lines;
    for (const auto& [name, t] : m_state->Times)
        if (t.Runs > 0)
            lines.push_back(std::format("{}: {} runs, a run {:.3f} ms from sent to back (on the GPU: in {:.3f}, shader {:.3f}, out {:.3f})", name, t.Runs,
                                        t.Wall / double(t.Runs), t.In / double(t.Runs), t.Shader / double(t.Runs), t.Out / double(t.Runs)));
    return lines;
}

} // namespace openshiina::platform
