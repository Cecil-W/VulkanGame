module;

#include <cstddef>

export module Renderer;

import std;
import std.compat;

import glm;
import glfw;
import stb_image;
import tinyobj;

import imgui;
import imgui_impl_glfw;
import imgui_impl_vulkan;

import vulkan;

const auto MODEL_PATH = "models/viking_room.obj";
const auto TEXTURE_PATH = "textures/viking_room.png";

// TODO: i could add the best practice layer
constexpr std::array validationLayers = {"VK_LAYER_KHRONOS_validation"};

const std::vector<const char*> deviceExtensions = {
    vk::KHRSwapchainExtensionName,
};

const uint32_t MAX_FRAMES_IN_FLIGHT = 2;

struct QueueFamilyIndices {
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete() { return graphicsFamily.has_value() && presentFamily.has_value(); }
};

struct SwapChainSupportDetails {
    vk::SurfaceCapabilitiesKHR capabilities;
    std::vector<vk::SurfaceFormat2KHR> formats;
    std::vector<vk::PresentModeKHR> presentModes;
};

struct Vertex {
    glm::vec3 pos;
    glm::vec3 color;
    glm::vec2 texCoord;

    static vk::VertexInputBindingDescription getBindingDescription() {
        return {
            .binding = 0,
            .stride = sizeof(Vertex),
            .inputRate = vk::VertexInputRate::eVertex,
        };
    }

    static std::array<vk::VertexInputAttributeDescription, 3> getAttributeDescriptions() {
        return {{
            {
                .location = 0,
                .binding = 0,
                .format = vk::Format::eR32G32B32Sfloat,
                .offset = offsetof(Vertex, pos),
            },
            {
                .location = 1,
                .binding = 0,
                .format = vk::Format::eR32G32B32Sfloat,
                .offset = offsetof(Vertex, color),
            },
            {
                .location = 2,
                .binding = 0,
                .format = vk::Format::eR32G32Sfloat,
                .offset = offsetof(Vertex, texCoord),
            },
        }};
    }

    friend bool operator==(const Vertex&, const Vertex&) = default;
};

template <>
struct std::hash<Vertex> {
    size_t operator()(Vertex const& vertex) const {
        return ((std::hash<glm::vec3>()(vertex.pos) ^ (std::hash<glm::vec3>()(vertex.color) << 1)) >> 1) ^
               (std::hash<glm::vec2>()(vertex.texCoord) << 1);
    }
};

struct UniformBufferObject {
    alignas(16) glm::mat4 model;
    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
};

#ifdef NDEBUG
constexpr bool enableValidationLayers = false;
#else
constexpr bool enableValidationLayers = true;
#endif

static bool hasStencilComponent(VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
}

static void check_vk_result(vk::Result err) {
    if (std::to_underlying(err) == 0)
        return;
    std::println(std::cerr, "[vulkan] Error: VkResult = {}", vk::to_string(err));
    if (std::to_underlying(err) < 0)
        abort();
}

std::atomic<float> viewport_x, viewport_y;
// float viewport_x, viewport_y;

export class HelloTriangleApplication {
  public:
    void run();
    HelloTriangleApplication();

  private:
    struct AllocatedImage {
        vk::raii::DeviceMemory memory = nullptr;
        vk::raii::Image image = nullptr;
    };

    struct AllocatedBuffer {
        vk::raii::DeviceMemory memory = nullptr;
        vk::raii::Buffer buffer = nullptr;
    };

    // WIP raii refactor
    vk::raii::Context m_context = {};
    vk::raii::Instance m_instance = nullptr;
    vk::raii::DebugUtilsMessengerEXT m_debugMessenger = nullptr;
    vk::raii::SurfaceKHR m_surface = nullptr;
    vk::raii::PhysicalDevice m_physicalDevice = nullptr;
    vk::raii::Device m_device = nullptr;
    // these two will probably be the same, could test if they are the same
    // because this would be faster (see chapter surface creation)
    vk::raii::Queue m_graphicsQueue = nullptr;
    vk::raii::Queue m_presentQueue = nullptr;
    uint32_t m_graphicsQueueIndex = 0;
    vk::raii::SwapchainKHR m_swapChain = nullptr;
    std::vector<vk::Image> m_swapChainImages;
    vk::Format m_swapChainImageFormat;
    vk::Extent2D m_swapChainExtent;
    std::vector<vk::raii::ImageView> m_swapChainImageViews;
    vk::raii::RenderPass m_renderPass = nullptr;
    std::vector<vk::raii::Framebuffer> m_swapChainFramebuffers;
    vk::raii::DescriptorSetLayout m_descriptorSetLayout = nullptr;
    vk::raii::PipelineLayout m_pipelineLayout = nullptr;
    vk::raii::Pipeline m_graphicsPipeline = nullptr;
    vk::raii::CommandPool m_commandPool = nullptr;

    // existing members
    GLFWwindow* m_window = nullptr;
    uint32_t m_window_width, m_window_height;

    ImGuiIO* m_io = nullptr;

    std::vector<Vertex> vertices;
    std::vector<uint32_t> vertexIndices;

    vk::raii::DescriptorPool m_descriptorPool = nullptr;
    std::vector<vk::raii::DescriptorSet> m_descriptorSets;

    std::vector<vk::raii::CommandBuffer> m_commandBuffers;

    std::vector<vk::raii::Semaphore> m_imageAvailableSemaphores;
    std::vector<vk::raii::Semaphore> m_renderFinishedSemaphores;
    std::vector<vk::raii::Fence> m_inFlightFences;
    uint32_t m_currentFrame = 0;

    AllocatedBuffer m_vertexBuffer{};

    AllocatedBuffer m_indexBuffer{};

    uint32_t m_mipLevels;
    AllocatedImage m_textureImage{};
    vk::raii::ImageView m_textureImageView = nullptr;

    AllocatedImage m_depthImage{};
    vk::raii::ImageView m_depthImageView = nullptr;

    vk::raii::Sampler m_textureSampler = nullptr;

    std::vector<AllocatedBuffer> m_uniformBuffers{};
    std::vector<void*> m_uniformBuffersMapped{};

    bool m_framebufferResized = false;

    void initWindow(int width, int height);
    void initVulkan();
    void mainLoop();
    void cleanup();

    void createInstance();

    bool checkValidationLayerSupport();

    [[nodiscard]] std::vector<const char*> getRequiredInstanceExtensions();

    static vk::Bool32 debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                    vk::DebugUtilsMessageTypeFlagsEXT messageType,
                                    const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData);

    vk::DebugUtilsMessengerCreateInfoEXT populateDebugMessengerCreateInfo();

    void setupDebugMessenger();

    void createSurface();

    // physical device helpers
    void pickPhysicalDevice();
    bool isDeviceSuitable(const vk::raii::PhysicalDevice& physicalDevice);
    QueueFamilyIndices findQueueFamilies(const vk::raii::PhysicalDevice& physicalDevice);
    static bool checkDeviceExtensionSupport(const vk::raii::PhysicalDevice& physicalDevice);
    SwapChainSupportDetails querySwapChainSupport(const vk::raii::PhysicalDevice& physicalDevice);
    vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormat2KHR>& availableFormats);
    vk::PresentModeKHR chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& availablePresentModes);

    void createLogicalDevice();

    vk::Extent2D chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& capabilities);

    void createSwapChain();

    void createImageViews();

    void createGraphicsPipeline();

    vk::raii::ShaderModule createShaderModule(std::span<const uint32_t> code);

    static std::vector<uint32_t> readSpirV(const std::filesystem::path& path);

    void createRenderPass();

    void createFrameBuffers();

    void createCommandPool();

    void createCommandBuffers();

    void recordCommandBuffer(vk::raii::CommandBuffer const& cmd, uint32_t imageIndex);

    void drawFrame();

    void createSyncObjects();

    void recreateSwapChain();

    void cleanupSwapChain();

    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties);

    [[nodiscard]] AllocatedBuffer createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage,
                                               vk::MemoryPropertyFlags properties);

    void copyBuffer(vk::Buffer srcBuffer, vk::Buffer dstBuffer, vk::DeviceSize size);

    [[nodiscard]] AllocatedImage createImage(uint32_t width, uint32_t height, uint32_t mipLevels, vk::Format format,
                                             vk::ImageTiling tiling, vk::ImageUsageFlags usage,
                                             vk::MemoryPropertyFlags memProperties);

    void copyBufferToImage(vk::Buffer buffer, vk::Image image, uint32_t width, uint32_t height);

    void createVertexBuffer();

    void createIndexBuffer();

    void createDescriptorSetLayout();

    void createUniformBuffers();

    void updateUniformBuffer(uint32_t currentImage);

    void createDescriptorPool();

    void createDescriptorSets();

    void createTextureImage();

    /* TODO: right now im always waiting for the command queue to idle,
     * for more performance i could create a command buffer that is shared,
     * records commands and asynchronous sends them
     */
    [[nodiscard]] vk::raii::CommandBuffer beginSingleTimeCommands();

    void endSingleTimeCommands(vk::raii::CommandBuffer const& commandBuffer);

    struct ImageTransition {
        vk::ImageLayout oldLayout;
        vk::ImageLayout newLayout;
        vk::PipelineStageFlags2 srcStage;
        vk::AccessFlags2 srcAccess;
        vk::PipelineStageFlags2 dstStage;
        vk::AccessFlags2 dstAccess;
        vk::ImageAspectFlags aspect = vk::ImageAspectFlagBits::eColor;
        uint32_t baseMipLevel = 0;
        uint32_t levelCount = 1;
    };

    static void transitionImage(vk::raii::CommandBuffer const& cmd, vk::Image image, ImageTransition const& trs);

    void transitionImageLayout(vk::Image image, vk::Format format, vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
                               uint32_t mipLevels);

    void createTextureImageView();

    vk::raii::ImageView createImageView(vk::Image image, vk::Format format, vk::ImageAspectFlags aspectFlags,
                                        uint32_t mipLevels);

    void createTextureSampler();

    vk::Format findDepthFormat();

    void createDepthResources();

    vk::Format findSupportedFormat(vk::ArrayProxy<const vk::Format> candidates, vk::ImageTiling tiling,
                                   vk::FormatFeatureFlags features) const;

    void loadModel();

    void initGUI();

    static void key_handler(GLFWwindow* window, int key, int scancode, int action, int mods);

    void generateMipmaps(vk::Image image, vk::Format imageFormat, int32_t texWidth, int32_t texHeight,
                         uint32_t mipLevels);
};

void HelloTriangleApplication::run() {
    initWindow(800, 600);
    initVulkan();
    initGUI();
    mainLoop();
    cleanup();
}

HelloTriangleApplication::HelloTriangleApplication() : m_io((ImGui::CreateContext(), &ImGui::GetIO())) {}

void HelloTriangleApplication::key_handler(GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action,
                                           [[maybe_unused]] int mods) {
    // TODO change later to escape mouse focus
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GLFW_TRUE);

    switch (key) {
    case GLFW_KEY_LEFT:
        viewport_x = viewport_x - 5.f;
        break;
    case GLFW_KEY_RIGHT:
        viewport_x = viewport_x + 5.f;
        break;
    case GLFW_KEY_UP:
        viewport_y = viewport_y - 5.f;
        break;
    case GLFW_KEY_DOWN:
        viewport_y = viewport_y + 5.f;
        break;
    case GLFW_KEY_UNKNOWN:
        std::println(std::cerr, "Unknown key pressed");
        break;
    default:
        break;
    }
}

void HelloTriangleApplication::initWindow(const int width, const int height) {
    m_window_width = width;
    m_window_height = height;

    glfwInit();

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    m_window = glfwCreateWindow(m_window_width, m_window_height, "Test", nullptr, nullptr);
    glfwSetWindowUserPointer(m_window, this);
    glfwSetFramebufferSizeCallback(m_window, framebufferResizeCallback);

    glfwSetKeyCallback(m_window, key_handler);
}

void HelloTriangleApplication::initVulkan() {
    createInstance();
    setupDebugMessenger();
    createSurface();
    pickPhysicalDevice();
    createLogicalDevice();
    createSwapChain();
    createImageViews();

    createRenderPass();
    createDescriptorSetLayout();
    createGraphicsPipeline();
    createCommandPool();
    createDepthResources();
    createFrameBuffers(); // depends on image views of the swapchain and depth
                          // buffer
    createTextureImage();
    createTextureImageView();
    createTextureSampler();
    loadModel();
    createVertexBuffer();
    createIndexBuffer();
    createUniformBuffers();
    createDescriptorPool();
    createDescriptorSets();
    createCommandBuffers();
    createSyncObjects();
}

void HelloTriangleApplication::createSwapChain() {
    auto swapChainSupport = querySwapChainSupport(m_physicalDevice);

    auto surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
    auto presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);
    auto extent = chooseSwapExtent(swapChainSupport.capabilities);

    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
    if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    vk::SwapchainCreateInfoKHR swapChainCreateInfo{
        .surface = *m_surface,
        .minImageCount = imageCount,
        .imageFormat = surfaceFormat.format,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
        .imageSharingMode = vk::SharingMode::eExclusive,
        .preTransform = swapChainSupport.capabilities.currentTransform,
        .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
        .presentMode = presentMode,
        .clipped = true,
        .oldSwapchain = *m_swapChain, // on the first init its nullptr, otherwise we pass it correctly
    };

    // we initialize with the default of shared graphics and present queue above,
    // and if not adapt it here
    QueueFamilyIndices indices = findQueueFamilies(m_physicalDevice);
    uint32_t queueFamilyIndices[] = {indices.graphicsFamily.value(), indices.presentFamily.value()};
    if (indices.graphicsFamily != indices.presentFamily) {
        swapChainCreateInfo.imageSharingMode = vk::SharingMode::eConcurrent;
        swapChainCreateInfo.queueFamilyIndexCount = 2;
        swapChainCreateInfo.pQueueFamilyIndices = queueFamilyIndices;
    }

    m_swapChain = m_device.createSwapchainKHR(swapChainCreateInfo);
    m_swapChainImageFormat = surfaceFormat.format;
    m_swapChainExtent = extent;

    m_swapChainImages = m_swapChain.getImages();
}

void HelloTriangleApplication::mainLoop() {
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();
        // Event loop

        // (After event loop)
        // Start the Dear ImGui frame
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        // layout GUI
        ImGui::ShowDemoWindow();
        {
            ImGui::SetNextWindowPos({0, 0});
            ImGui::Begin("Frame Rate");
            ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / m_io->Framerate, m_io->Framerate);
            ImGui::End();
        }

        // Render GUI
        ImGui::Render();

        drawFrame();
    }
    m_device.waitIdle();
}

void HelloTriangleApplication::cleanup() {
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    cleanupSwapChain();
    m_swapChain = nullptr;
    m_surface = nullptr;

    // TODO wrap in an RAII class, which is declared before m_instance, then i could remove the cleanup above
    glfwDestroyWindow(m_window);
    glfwTerminate();
}

void HelloTriangleApplication::createInstance() {
    if constexpr (enableValidationLayers) {
        if (!checkValidationLayerSupport()) {
            throw std::runtime_error("validation layers requested, but not available!");
        }
    }

    vk::ApplicationInfo appInfo{
        .pApplicationName = "Hello Triangle",
        .applicationVersion = vk::makeApiVersion(0, 1, 0, 0),
        .pEngineName = "No Engine",
        .engineVersion = vk::makeApiVersion(0, 1, 0, 0),
        .apiVersion = vk::ApiVersion14,
    };

    auto extensions = getRequiredInstanceExtensions();

    vk::InstanceCreateInfo instanceCreateInfo{
        .pApplicationInfo = &appInfo,
    };

    instanceCreateInfo.setPEnabledExtensionNames(extensions);

    if constexpr (enableValidationLayers) {
        instanceCreateInfo.setPEnabledLayerNames(validationLayers);
        auto debugCreateInfo = populateDebugMessengerCreateInfo();
        instanceCreateInfo.pNext = &debugCreateInfo;
        m_instance = m_context.createInstance(instanceCreateInfo);
    } else {
        m_instance = m_context.createInstance(instanceCreateInfo);
    }
}

bool HelloTriangleApplication::checkValidationLayerSupport() {
    auto availableLayers = m_context.enumerateInstanceLayerProperties();
    return std::ranges::all_of(validationLayers, [&](const char* wanted) {
        return std::ranges::any_of(
            availableLayers, [&](const vk::LayerProperties& p) { return std::string_view{p.layerName} == wanted; });
    });
}

[[nodiscard]]
std::vector<const char*> HelloTriangleApplication::getRequiredInstanceExtensions() {
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // vvvv == vector (first, last)
    std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
    extensions.push_back(vk::KHRGetSurfaceCapabilities2ExtensionName);
    if constexpr (enableValidationLayers) {
        extensions.push_back(vk::EXTDebugUtilsExtensionName);
    }

    return extensions;
}

vk::Bool32 HelloTriangleApplication::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                                   vk::DebugUtilsMessageTypeFlagsEXT messageType,
                                                   const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
                                                   void* pUserData) {
    std::println(std::cerr, "[{}][{}] {}", vk::to_string(messageSeverity), vk::to_string(messageType),
                 pCallbackData->pMessage);
    return vk::False;
}

vk::DebugUtilsMessengerCreateInfoEXT HelloTriangleApplication::populateDebugMessengerCreateInfo() {
    using enum vk::DebugUtilsMessageSeverityFlagBitsEXT;
    using enum vk::DebugUtilsMessageTypeFlagBitsEXT;
    return {
        .messageSeverity = eWarning | eError,
        .messageType = eGeneral | eValidation | ePerformance,
        .pfnUserCallback = debugCallback,
    };
}

void HelloTriangleApplication::setupDebugMessenger() {
    if constexpr (!enableValidationLayers)
        return;

    auto createInfo = populateDebugMessengerCreateInfo();
    m_debugMessenger = m_instance.createDebugUtilsMessengerEXT(createInfo);
}

void HelloTriangleApplication::pickPhysicalDevice() {
    auto physicalDevices = m_instance.enumeratePhysicalDevices();
    if (physicalDevices.empty())
        throw std::runtime_error("failed to find GPUs with Vulkan Support!");

    auto suitable_devices =
        std::ranges::find_if(physicalDevices, [&](auto const& device) { return isDeviceSuitable(device); });
    if (suitable_devices == physicalDevices.end()) {
        throw std::runtime_error("failed to find suitable GPU!");
    }
    m_physicalDevice = *suitable_devices;
}

bool HelloTriangleApplication::isDeviceSuitable(const vk::raii::PhysicalDevice& physicalDevice) {
    auto indices = findQueueFamilies(physicalDevice);
    if (!indices.isComplete()) {
        return false;
    }
    if (!checkDeviceExtensionSupport(physicalDevice)) {
        return false;
    }

    auto swapChainSupport = querySwapChainSupport(physicalDevice);
    if (swapChainSupport.formats.empty() || swapChainSupport.presentModes.empty()) {
        return false;
    }

    if (physicalDevice.getProperties2().properties.apiVersion < vk::ApiVersion13) {
        return false;
    }

    auto featureList = physicalDevice.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
    auto const& features = featureList.get<vk::PhysicalDeviceFeatures2>().features;
    auto const& featuresVk13 = featureList.get<vk::PhysicalDeviceVulkan13Features>();
    return features.samplerAnisotropy && featuresVk13.dynamicRendering && featuresVk13.synchronization2;
}

QueueFamilyIndices HelloTriangleApplication::findQueueFamilies(const vk::raii::PhysicalDevice& physicalDevice) {
    QueueFamilyIndices indices;

    auto queueFamilies = physicalDevice.getQueueFamilyProperties2();

    // checking which queue familiy has graphics capability and can present on our
    // surface
    for (auto [i, queueFamily] : std::views::enumerate(queueFamilies)) {
        auto index = static_cast<uint32_t>(i);
        if (queueFamily.queueFamilyProperties.queueFlags & vk::QueueFlagBits::eGraphics) {
            indices.graphicsFamily = index;
        }
        // check if this device has a present queue
        if (physicalDevice.getSurfaceSupportKHR(index, *m_surface)) {
            indices.presentFamily = index;
        }
        if (indices.isComplete())
            break;
    }

    return indices;
}

void HelloTriangleApplication::createLogicalDevice() {
    // queues
    QueueFamilyIndices indices = findQueueFamilies(m_physicalDevice);

    std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
    std::set<uint32_t> uniqueQueueFamilies = {indices.graphicsFamily.value(), indices.presentFamily.value()};

    float queuePriority = 1.0f;
    for (uint32_t queueFamily : uniqueQueueFamilies) {
        queueCreateInfos.push_back({
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        });
    }

    // maybe this should be combined with the features in 'isDeviceSuitable'
    vk::PhysicalDeviceFeatures2 deviceFeatures{
        .features = {.samplerAnisotropy = vk::True},
    };

    vk::StructureChain<vk::DeviceCreateInfo, vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features> chain{
        {
            .queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
            .pQueueCreateInfos = queueCreateInfos.data(),
            .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
            .ppEnabledExtensionNames = deviceExtensions.data(),
        },
        {.features = {.samplerAnisotropy = vk::True}},
        {.synchronization2 = vk::True, .dynamicRendering = vk::True},
    };

    m_device = m_physicalDevice.createDevice(chain.get<vk::DeviceCreateInfo>());

    m_graphicsQueueIndex = indices.graphicsFamily.value();
    m_graphicsQueue = m_device.getQueue(m_graphicsQueueIndex, 0);
    m_presentQueue = m_device.getQueue(*indices.presentFamily, 0);
}

void HelloTriangleApplication::createSurface() {
    VkSurfaceKHR raw = nullptr;
    if (static_cast<vk::Result>(glfwCreateWindowSurface(*m_instance, m_window, nullptr, &raw)) !=
        vk::Result::eSuccess) {
        throw std::runtime_error("failed to create window surface!");
    }
    m_surface = vk::raii::SurfaceKHR{m_instance, raw};
}

bool HelloTriangleApplication::checkDeviceExtensionSupport(const vk::raii::PhysicalDevice& physicalDevice) {
    auto availableExtensions = physicalDevice.enumerateDeviceExtensionProperties();

    return std::ranges::all_of(deviceExtensions, [&](const char* wanted) {
        return std::ranges::any_of(availableExtensions, [&](const vk::ExtensionProperties& ext) {
            return std::string_view{ext.extensionName} == wanted;
        });
    });
}

SwapChainSupportDetails
HelloTriangleApplication::querySwapChainSupport(const vk::raii::PhysicalDevice& physicalDevice) {
    SwapChainSupportDetails details;
    vk::PhysicalDeviceSurfaceInfo2KHR surfaceInfo = {.surface = *m_surface};

    details.capabilities = physicalDevice.getSurfaceCapabilities2KHR(surfaceInfo).surfaceCapabilities;
    details.formats = physicalDevice.getSurfaceFormats2KHR(surfaceInfo);
    details.presentModes = physicalDevice.getSurfacePresentModesKHR(m_surface);

    return details;
}

vk::SurfaceFormatKHR
HelloTriangleApplication::chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormat2KHR>& availableFormats) {
    constexpr vk::SurfaceFormatKHR wantedFormat = {
        .format = vk::Format::eB8G8R8A8Srgb,
        .colorSpace = vk::ColorSpaceKHR::eSrgbNonlinear,
    };

    auto it = std::ranges::find(availableFormats, wantedFormat, &vk::SurfaceFormat2KHR::surfaceFormat);
    return it != availableFormats.end() ? it->surfaceFormat : availableFormats[0].surfaceFormat;
}

vk::PresentModeKHR
HelloTriangleApplication::chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& availablePresentModes) {
    return std::ranges::contains(availablePresentModes, vk::PresentModeKHR::eMailbox) ? vk::PresentModeKHR::eMailbox
                                                                                      : vk::PresentModeKHR::eFifo;
}

vk::Extent2D HelloTriangleApplication::chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& capabilities) {
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    } else {
        int width, height;
        glfwGetFramebufferSize(m_window, &width, &height);

        return {
            .width = std::clamp(static_cast<uint32_t>(width), capabilities.minImageExtent.width,
                                capabilities.maxImageExtent.width),
            .height = std::clamp(static_cast<uint32_t>(height), capabilities.minImageExtent.height,
                                 capabilities.maxImageExtent.height),
        };
    }
}

void HelloTriangleApplication::createImageViews() {
    m_swapChainImageViews.clear();

    for (auto const& image : m_swapChainImages) {
        m_swapChainImageViews.emplace_back(
            createImageView(image, m_swapChainImageFormat, vk::ImageAspectFlagBits::eColor, 1));
    }
}

void HelloTriangleApplication::createGraphicsPipeline() {
    auto vertShaderCode = readSpirV("shaders/shader.vert.spv");
    auto fragShaderCode = readSpirV("shaders/shader.frag.spv");

    auto vertShaderModule = createShaderModule(vertShaderCode);
    auto fragShaderModule = createShaderModule(fragShaderCode);

    std::array<vk::PipelineShaderStageCreateInfo, 2> shaderStages = {{
        {
            .stage = vk::ShaderStageFlagBits::eVertex,
            .module = vertShaderModule,
            .pName = "main",
        },
        {
            .stage = vk::ShaderStageFlagBits::eFragment,
            .module = fragShaderModule,
            .pName = "main",
        },
    }};

    auto bindingDescription = Vertex::getBindingDescription();
    auto attributeDescriptions = Vertex::getAttributeDescriptions();
    vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDescription,
        .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
        .pVertexAttributeDescriptions = attributeDescriptions.data(),
    };

    vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
        .topology = vk::PrimitiveTopology::eTriangleList,
        .primitiveRestartEnable = vk::False,
    };

    vk::PipelineViewportStateCreateInfo viewportState{
        .viewportCount = 1,
        .scissorCount = 1,
    };

    std::array<vk::DynamicState, 2> dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
    vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = dynamicStates.size(),
        .pDynamicStates = dynamicStates.data(),
    };

    vk::PipelineRasterizationStateCreateInfo rasterizer{
        .depthClampEnable = vk::False,
        .rasterizerDiscardEnable = vk::False,
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = vk::CullModeFlagBits::eBack,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .depthBiasEnable = vk::False,
        .lineWidth = 1.0f,
    };

    vk::PipelineMultisampleStateCreateInfo multisampling{
        .rasterizationSamples = vk::SampleCountFlagBits::e1,
        .sampleShadingEnable = vk::False,
        .minSampleShading = 1.0f,
        .pSampleMask = nullptr,
        .alphaToCoverageEnable = vk::False,
        .alphaToOneEnable = vk::False,
    };

    vk::PipelineColorBlendAttachmentState colorBlendAttachment{
        .blendEnable = vk::False,
        .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                          vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
    };

    vk::PipelineColorBlendStateCreateInfo colorBlending{
        .logicOpEnable = vk::False,
        .logicOp = vk::LogicOp::eCopy,
        .attachmentCount = 1,
        .pAttachments = &colorBlendAttachment,
        .blendConstants = {{
            0.0f,
            0.0f,
            0.0f,
            0.0f,
        }},
    };

    vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = vk::True,
        .depthWriteEnable = vk::True,
        .depthCompareOp = vk::CompareOp::eLess,
        .depthBoundsTestEnable = vk::False,
        .stencilTestEnable = vk::False,
        .front = {},            // Optional
        .back = {},             // Optional
        .minDepthBounds = 0.0f, // Optional
        .maxDepthBounds = 1.0f, // Optional
    };

    vk::PipelineLayoutCreateInfo pipelineLayoutInfo{
        .setLayoutCount = 1,
        .pSetLayouts = &(*m_descriptorSetLayout),
        .pushConstantRangeCount = 0,
        .pPushConstantRanges = nullptr,
    };

    m_pipelineLayout = m_device.createPipelineLayout(pipelineLayoutInfo);

    vk::GraphicsPipelineCreateInfo pipelineInfo{
        .stageCount = 2,
        .pStages = shaderStages.data(),
        .pVertexInputState = &vertexInputInfo,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &viewportState,
        .pRasterizationState = &rasterizer,
        .pMultisampleState = &multisampling,
        .pDepthStencilState = &depthStencil,
        .pColorBlendState = &colorBlending,
        .pDynamicState = &dynamicState,
        .layout = *m_pipelineLayout,
        .renderPass = *m_renderPass,
        .subpass = 0,
    };

    m_graphicsPipeline = m_device.createGraphicsPipeline(nullptr, pipelineInfo);
}

std::vector<uint32_t> HelloTriangleApplication::readSpirV(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);

    if (!file.is_open())
        throw std::runtime_error(std::format("failed to open file! Name: {0}", path.string()));

    const size_t fileSize = static_cast<size_t>(file.tellg());
    if (fileSize % sizeof(uint32_t) != 0)
        throw std::runtime_error(std::format("SPIR-V file size not a multiple of 4: {}", path.string()));

    std::vector<uint32_t> buffer(fileSize / sizeof(uint32_t));

    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(fileSize));

    return buffer;
}

void HelloTriangleApplication::createRenderPass() {
    vk::AttachmentDescription colorAttachment{};
    colorAttachment.format = m_swapChainImageFormat;
    colorAttachment.samples = vk::SampleCountFlagBits::e1;
    colorAttachment.loadOp = vk::AttachmentLoadOp::eClear;
    colorAttachment.storeOp = vk::AttachmentStoreOp::eStore;
    colorAttachment.stencilLoadOp = vk::AttachmentLoadOp::eDontCare;
    colorAttachment.stencilStoreOp = vk::AttachmentStoreOp::eDontCare;
    colorAttachment.initialLayout = vk::ImageLayout::eUndefined;
    colorAttachment.finalLayout = vk::ImageLayout::ePresentSrcKHR;

    vk::AttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = vk::ImageLayout::eColorAttachmentOptimal;

    vk::AttachmentDescription depthAttachment{};
    depthAttachment.format = findDepthFormat();
    depthAttachment.samples = vk::SampleCountFlagBits::e1;
    depthAttachment.loadOp = vk::AttachmentLoadOp::eClear;
    depthAttachment.storeOp = vk::AttachmentStoreOp::eDontCare;
    depthAttachment.stencilLoadOp = vk::AttachmentLoadOp::eDontCare;
    depthAttachment.stencilStoreOp = vk::AttachmentStoreOp::eDontCare;
    depthAttachment.initialLayout = vk::ImageLayout::eUndefined;
    depthAttachment.finalLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;

    vk::AttachmentReference depthAttachmentRef{.attachment = 1,
                                               .layout = vk::ImageLayout::eDepthStencilAttachmentOptimal};

    std::array<vk::AttachmentDescription, 2> attachments{colorAttachment, depthAttachment};

    vk::SubpassDescription subpass{};
    subpass.pipelineBindPoint = vk::PipelineBindPoint::eGraphics;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    vk::SubpassDependency subpassDependency{};
    subpassDependency.srcSubpass = vk::SubpassExternal;
    subpassDependency.srcStageMask =
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests;
    subpassDependency.srcAccessMask = vk::AccessFlagBits::eNone;
    subpassDependency.dstSubpass = 0;
    subpassDependency.dstStageMask =
        vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests;
    subpassDependency.dstAccessMask =
        vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite;

    vk::RenderPassCreateInfo renderPassInfo{};
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &subpassDependency;

    m_renderPass = m_device.createRenderPass(renderPassInfo);
}

void HelloTriangleApplication::createFrameBuffers() {
    m_swapChainFramebuffers.clear();
    for (auto const& imageView : m_swapChainImageViews) {
        std::array<vk::ImageView, 2> attachments = {*imageView, *m_depthImageView};

        vk::FramebufferCreateInfo framebufferInfo{
            .renderPass = *m_renderPass,
            .attachmentCount = static_cast<uint32_t>(attachments.size()),
            .pAttachments = attachments.data(),
            .width = m_swapChainExtent.width,
            .height = m_swapChainExtent.height,
            .layers = 1,
        };

        m_swapChainFramebuffers.push_back(
            m_device.createFramebuffer(reinterpret_cast<const vk::FramebufferCreateInfo&>(framebufferInfo)));
    }
}

void HelloTriangleApplication::createCommandPool() {
    QueueFamilyIndices queueFamilyIndices = findQueueFamilies(m_physicalDevice);

    vk::CommandPoolCreateInfo poolInfo{
        .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = queueFamilyIndices.graphicsFamily.value(),
    };

    m_commandPool = m_device.createCommandPool(poolInfo);
}

void HelloTriangleApplication::createCommandBuffers() {
    m_commandBuffers.reserve(MAX_FRAMES_IN_FLIGHT);
    vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = *m_commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = MAX_FRAMES_IN_FLIGHT,
    };
    m_commandBuffers = m_device.allocateCommandBuffers(allocInfo);
}

void HelloTriangleApplication::recordCommandBuffer(vk::raii::CommandBuffer const& cmd, uint32_t imageIndex) {
    cmd.begin({});

    std::array<vk::ClearValue, 2> clearValues{
        vk::ClearColorValue{0.0f, 0.0f, 0.0f, 1.0f},
        vk::ClearDepthStencilValue{1.0f, 0},
    }; // Note: Order must be the same as the attachments

    vk::RenderPassBeginInfo renderPassInfo{
        .renderPass = *m_renderPass,
        .framebuffer = *m_swapChainFramebuffers[imageIndex],
        .renderArea = {.offset = {0, 0}, .extent = m_swapChainExtent},
        .clearValueCount = static_cast<uint32_t>(clearValues.size()),
        .pClearValues = clearValues.data(),
    };

    cmd.beginRenderPass(renderPassInfo, vk::SubpassContents::eInline);
    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, m_graphicsPipeline);

    vk::Viewport viewport{
        .x = viewport_x,
        .y = viewport_y,
        .width = static_cast<float>(m_swapChainExtent.width),
        .height = static_cast<float>(m_swapChainExtent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
    cmd.setViewport(0, viewport);

    vk::Rect2D scissor{
        .offset = {.x = 0, .y = 0},
        .extent = m_swapChainExtent,
    };
    cmd.setScissor(0, scissor);
    cmd.bindVertexBuffers(0, *m_vertexBuffer.buffer, {0});
    cmd.bindIndexBuffer(m_indexBuffer.buffer, 0, vk::IndexType::eUint32);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, m_pipelineLayout, 0, *m_descriptorSets[m_currentFrame],
                           {});
    cmd.drawIndexed(vertexIndices.size(), 1, 0, 0, 0);

    // Record DrawData into commandbuffer after we called drawIndexed
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), *cmd);

    cmd.endRenderPass();
    cmd.end();
}

void HelloTriangleApplication::drawFrame() {
    constexpr auto NO_TIMEOUT = std::numeric_limits<uint64_t>::max();
    std::ignore = m_device.waitForFences(*m_inFlightFences[m_currentFrame], vk::True, NO_TIMEOUT);

    auto [result, imageIndex] = m_swapChain.acquireNextImage(NO_TIMEOUT, m_imageAvailableSemaphores[m_currentFrame]);
    if (result == vk::Result::eErrorOutOfDateKHR) {
        recreateSwapChain();
        return;
    } else if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    m_device.resetFences(*m_inFlightFences[m_currentFrame]);
    m_commandBuffers[m_currentFrame].reset();
    recordCommandBuffer(m_commandBuffers[m_currentFrame], imageIndex);
    updateUniformBuffer(m_currentFrame);

    vk::PipelineStageFlags waitStages = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    vk::SubmitInfo submitInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*m_imageAvailableSemaphores[m_currentFrame],
        .pWaitDstStageMask = &waitStages,
        .commandBufferCount = 1,
        .pCommandBuffers = &*m_commandBuffers[m_currentFrame],
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &*m_renderFinishedSemaphores[imageIndex],
    };
    m_graphicsQueue.submit(submitInfo, m_inFlightFences[m_currentFrame]);

    vk::PresentInfoKHR presentInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*m_renderFinishedSemaphores[imageIndex],
        .swapchainCount = 1,
        .pSwapchains = &*m_swapChain,
        .pImageIndices = &imageIndex,
    };
    auto presentResult = m_presentQueue.presentKHR(presentInfo);
    if (presentResult == vk::Result::eErrorOutOfDateKHR || presentResult == vk::Result::eSuboptimalKHR ||
        m_framebufferResized) {
        m_framebufferResized = false;
        recreateSwapChain();
    } else if (presentResult != vk::Result::eSuccess) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void HelloTriangleApplication::createSyncObjects() {
    m_imageAvailableSemaphores.reserve(MAX_FRAMES_IN_FLIGHT);
    m_inFlightFences.reserve(MAX_FRAMES_IN_FLIGHT);

    vk::SemaphoreCreateInfo semaphoreInfo{};

    vk::FenceCreateInfo fenceInfo{.flags = vk::FenceCreateFlagBits::eSignaled};
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        m_imageAvailableSemaphores.emplace_back(m_device, vk::SemaphoreCreateInfo{});
        m_inFlightFences.emplace_back(m_device, fenceInfo);
    }

    auto const imageCount = m_swapChainImages.size();
    m_renderFinishedSemaphores.reserve(imageCount);
    for (size_t i = 0; i < imageCount; i++) {
        m_renderFinishedSemaphores.emplace_back(m_device, vk::SemaphoreCreateInfo{});
    }
}

void HelloTriangleApplication::recreateSwapChain() {
    int width = 0, height = 0;
    glfwGetFramebufferSize(m_window, &width, &height);
    while (width == 0 || height == 0) {
        glfwGetFramebufferSize(m_window, &width, &height);
        glfwWaitEvents();
    }

    m_device.waitIdle();

    cleanupSwapChain();

    createSwapChain();
    createImageViews();
    createDepthResources();
    createFrameBuffers();
}

void HelloTriangleApplication::cleanupSwapChain() {
    m_depthImageView = nullptr;
    m_depthImage = {};

    m_swapChainFramebuffers.clear();

    m_swapChainImageViews.clear();
}

void HelloTriangleApplication::framebufferResizeCallback(GLFWwindow* window, [[maybe_unused]] int width,
                                                         [[maybe_unused]] int height) {
    auto app = reinterpret_cast<HelloTriangleApplication*>(glfwGetWindowUserPointer(window));
    app->m_framebufferResized = true;
}

void HelloTriangleApplication::createVertexBuffer() {
    vk::DeviceSize bufferSize = sizeof(vertices[0]) * vertices.size();

    auto buffer = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc,
                               vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

    auto* data = static_cast<Vertex*>(buffer.memory.mapMemory(0, bufferSize));
    std::ranges::copy(vertices, data);
    buffer.memory.unmapMemory();

    m_vertexBuffer =
        createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer,
                     vk::MemoryPropertyFlagBits::eDeviceLocal);

    copyBuffer(buffer.buffer, m_vertexBuffer.buffer, bufferSize);
}

void HelloTriangleApplication::createIndexBuffer() {
    vk::DeviceSize bufferSize = sizeof(vertexIndices[0]) * vertexIndices.size();

    auto buffer = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc,
                               vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

    auto* data = static_cast<uint32_t*>(buffer.memory.mapMemory(0, bufferSize));
    std::ranges::copy(vertexIndices, data);
    buffer.memory.unmapMemory();

    m_indexBuffer =
        createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
                     vk::MemoryPropertyFlagBits::eDeviceLocal);

    copyBuffer(buffer.buffer, m_indexBuffer.buffer, bufferSize);
}

void HelloTriangleApplication::createDescriptorSetLayout() {
    std::array<vk::DescriptorSetLayoutBinding, 2> bindings = {{
        {
            .binding = 0,
            .descriptorType = vk::DescriptorType::eUniformBuffer,
            .descriptorCount = 1,
            .stageFlags = vk::ShaderStageFlagBits::eVertex,
            .pImmutableSamplers = nullptr,
        },
        {
            .binding = 1,
            .descriptorType = vk::DescriptorType::eCombinedImageSampler,
            .descriptorCount = 1,
            .stageFlags = vk::ShaderStageFlagBits::eFragment,
            .pImmutableSamplers = nullptr,
        },
    }};

    vk::DescriptorSetLayoutCreateInfo layoutInfo{
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };

    m_descriptorSetLayout = m_device.createDescriptorSetLayout(layoutInfo);
}

void HelloTriangleApplication::createUniformBuffers() {
    vk::DeviceSize bufferSize = sizeof(UniformBufferObject);

    m_uniformBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        m_uniformBuffers.push_back(
            createBuffer(bufferSize, vk::BufferUsageFlagBits::eUniformBuffer,
                         vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent));
        m_uniformBuffersMapped[i] = m_uniformBuffers[i].memory.mapMemory(0, bufferSize);
    }
}

void HelloTriangleApplication::updateUniformBuffer(uint32_t currentImage) {
    static auto startTime = std::chrono::high_resolution_clock::now();

    auto currentTime = std::chrono::high_resolution_clock::now();
    auto diff = currentTime - startTime;
    // still compiles, probably just an error with
    float time = std::chrono::duration<float, std::chrono::seconds::period>(diff).count();

    UniformBufferObject ubo{};
    ubo.model = glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    ubo.view = glm::lookAt(glm::vec3(2.0f), glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    ubo.proj =
        glm::perspective(glm::radians(45.0f), m_swapChainExtent.width / (float)m_swapChainExtent.height, 0.1f, 10.0f);
    ubo.proj[1][1] *= -1;
    memcpy(m_uniformBuffersMapped[currentImage], &ubo, sizeof(ubo));
}

void HelloTriangleApplication::createDescriptorPool() {
    std::array<vk::DescriptorPoolSize, 2> poolSizes{{
        {
            .type = vk::DescriptorType::eUniformBuffer,
            .descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT),
        },
        {
            .type = vk::DescriptorType::eCombinedImageSampler,
            .descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT),
        },
    }};
    vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT),
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };
    m_descriptorPool = m_device.createDescriptorPool(poolInfo);
}

void HelloTriangleApplication::createDescriptorSets() {
    std::array<vk::DescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(m_descriptorSetLayout);
    vk::DescriptorSetAllocateInfo allocInfo{
        .descriptorPool = m_descriptorPool,
        .descriptorSetCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT),
        .pSetLayouts = layouts.data(),
    };

    m_descriptorSets.reserve(MAX_FRAMES_IN_FLIGHT);
    m_descriptorSets = m_device.allocateDescriptorSets(allocInfo);

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vk::DescriptorBufferInfo bufferInfo{
            .buffer = *m_uniformBuffers[i].buffer,
            .offset = 0,
            .range = sizeof(UniformBufferObject),
        };

        vk::DescriptorImageInfo imageInfo{
            .sampler = *m_textureSampler,
            .imageView = *m_textureImageView,
            .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
        };

        std::array<vk::WriteDescriptorSet, 2> descriptorWrites{{
            {.dstSet = m_descriptorSets[i],
             .dstBinding = 0,
             .dstArrayElement = 0,
             .descriptorCount = 1,
             .descriptorType = vk::DescriptorType::eUniformBuffer,
             .pBufferInfo = &bufferInfo},
            {.dstSet = m_descriptorSets[i],
             .dstBinding = 1,
             .dstArrayElement = 0,
             .descriptorCount = 1,
             .descriptorType = vk::DescriptorType::eCombinedImageSampler,
             .pImageInfo = &imageInfo},
        }};

        m_device.updateDescriptorSets(descriptorWrites, {});
    }
}

/// loads texture into a buffer and creats the image to transfer into
void HelloTriangleApplication::createTextureImage() {
    int texWidth, texHeight, texChannels;
    stbi_uc* pixels = stbi_load(TEXTURE_PATH, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
    if (pixels == nullptr) {
        throw std::runtime_error("failed to load texture image!");
    }
    vk::DeviceSize imageSize = texWidth * texHeight * 4;
    m_mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texWidth, texHeight)))) + 1;

    // creating host visable memory, maping it, and then copying the pixels to it
    auto buffer = createBuffer(imageSize, vk::BufferUsageFlagBits::eTransferSrc,
                               vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

    void* data = buffer.memory.mapMemory(0, imageSize);
    memcpy(data, pixels, static_cast<size_t>(imageSize));
    buffer.memory.unmapMemory();

    stbi_image_free(pixels);

    m_textureImage = createImage(texWidth, texHeight, m_mipLevels, vk::Format::eR8G8B8A8Srgb, vk::ImageTiling::eOptimal,
                                 vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst |
                                     vk::ImageUsageFlagBits::eSampled,
                                 vk::MemoryPropertyFlagBits::eDeviceLocal);

    auto cmd = beginSingleTimeCommands();
    transitionImage(cmd, m_textureImage.image,
                    {
                        .oldLayout = vk::ImageLayout::eUndefined,
                        .newLayout = vk::ImageLayout::eTransferDstOptimal,
                        .srcStage = vk::PipelineStageFlagBits2::eNone,
                        .srcAccess = vk::AccessFlagBits2::eNone,
                        .dstStage = vk::PipelineStageFlagBits2::eCopy,
                        .dstAccess = vk::AccessFlagBits2::eTransferWrite,
                        .levelCount = m_mipLevels,
                    });
    endSingleTimeCommands(cmd);

    copyBufferToImage(*buffer.buffer, m_textureImage.image, static_cast<uint32_t>(texWidth),
                      static_cast<uint32_t>(texHeight));

    // Transition it to a optimal layout for the fragment shader to read it,
    // during the mipMap generation

    generateMipmaps(m_textureImage.image, vk::Format::eR8G8B8A8Srgb, texWidth, texHeight, m_mipLevels);
}

vk::raii::CommandBuffer HelloTriangleApplication::beginSingleTimeCommands() {
    vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = *m_commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1,
    };

    auto commandBuffer = std::move(m_device.allocateCommandBuffers(allocInfo)[0]);
    commandBuffer.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

    return commandBuffer;
}

void HelloTriangleApplication::endSingleTimeCommands(vk::raii::CommandBuffer const& commandBuffer) {
    commandBuffer.end();

    vk::SubmitInfo submitInfo{
        .commandBufferCount = 1,
        .pCommandBuffers = &*commandBuffer,
    };

    m_graphicsQueue.submit(submitInfo);
    m_graphicsQueue.waitIdle();
}

vk::raii::ShaderModule HelloTriangleApplication::createShaderModule(std::span<const uint32_t> code) {
    vk::ShaderModuleCreateInfo createInfo{
        .codeSize = code.size_bytes(),
        .pCode = reinterpret_cast<const uint32_t*>(code.data()),
    };

    return m_device.createShaderModule(createInfo);
}

uint32_t HelloTriangleApplication::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) {
    auto memProps = m_physicalDevice.getMemoryProperties2();

    for (uint32_t i = 0; i < memProps.memoryProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) &&
            (memProps.memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

HelloTriangleApplication::AllocatedBuffer HelloTriangleApplication::createBuffer(vk::DeviceSize size,
                                                                                 vk::BufferUsageFlags usage,
                                                                                 vk::MemoryPropertyFlags properties) {

    AllocatedBuffer result{};
    vk::BufferCreateInfo bufferInfo{
        .size = size,
        .usage = usage,
        .sharingMode = vk::SharingMode::eExclusive,
    };
    result.buffer = m_device.createBuffer(bufferInfo);

    vk::MemoryRequirements memRequirements = result.buffer.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{
        .allocationSize = memRequirements.size,
        .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties),
    };
    result.memory = m_device.allocateMemory(allocInfo);
    result.buffer.bindMemory(result.memory, 0);

    return result;
}

void HelloTriangleApplication::copyBuffer(vk::Buffer srcBuffer, vk::Buffer dstBuffer, vk::DeviceSize size) {
    auto cmd = beginSingleTimeCommands();

    vk::BufferCopy copyRegion{
        .size = size,
    };
    cmd.copyBuffer(srcBuffer, dstBuffer, copyRegion);

    endSingleTimeCommands(cmd);
}

void HelloTriangleApplication::transitionImage(vk::raii::CommandBuffer const& cmd, vk::Image image,
                                               ImageTransition const& trs) {
    vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = trs.srcStage,
        .srcAccessMask = trs.srcAccess,
        .dstStageMask = trs.dstStage,
        .dstAccessMask = trs.dstAccess,
        .oldLayout = trs.oldLayout,
        .newLayout = trs.newLayout,
        .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
        .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
        .image = image,
        .subresourceRange =
            {
                .aspectMask = trs.aspect,
                .baseMipLevel = trs.baseMipLevel,
                .levelCount = trs.levelCount,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };
    cmd.pipelineBarrier2({.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier});
}

void HelloTriangleApplication::transitionImageLayout(vk::Image image, vk::Format format, vk::ImageLayout oldLayout,
                                                     vk::ImageLayout newLayout, uint32_t mipLevels) {
    auto commandBuffer = beginSingleTimeCommands();

    vk::PipelineStageFlags sourceStage;
    vk::PipelineStageFlags destinationStage;

    vk::ImageMemoryBarrier barrier{
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
        .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
        .image = image,
    };
    vk::ImageAspectFlags aspectMask = (newLayout == vk::ImageLayout::eDepthStencilAttachmentOptimal)
                                          ? vk::ImageAspectFlagBits::eDepth
                                          : vk::ImageAspectFlagBits::eColor;
    if (hasStencilComponent(format)) {
        aspectMask |= vk::ImageAspectFlagBits::eStencil;
    }
    barrier.subresourceRange.aspectMask = aspectMask;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = mipLevels;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal) {
        barrier.srcAccessMask = {};
        sourceStage = vk::PipelineStageFlagBits::eTopOfPipe;
        barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;
        destinationStage = vk::PipelineStageFlagBits::eTransfer;
    } else if (oldLayout == vk::ImageLayout::eTransferDstOptimal &&
               newLayout == vk::ImageLayout::eShaderReadOnlyOptimal) {
        barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
        sourceStage = vk::PipelineStageFlagBits::eTransfer;
        barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;
        destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
    } else if (oldLayout == vk::ImageLayout::eUndefined &&
               newLayout == vk::ImageLayout::eDepthStencilAttachmentOptimal) {
        barrier.srcAccessMask = {};
        barrier.dstAccessMask =
            vk::AccessFlagBits::eDepthStencilAttachmentRead | vk::AccessFlagBits::eDepthStencilAttachmentWrite;

        sourceStage = vk::PipelineStageFlagBits::eTopOfPipe;
        destinationStage = vk::PipelineStageFlagBits::eEarlyFragmentTests;
    } else {
        throw std::invalid_argument("unsupported layout transition!");
    }

    commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, nullptr, nullptr, barrier);

    endSingleTimeCommands(commandBuffer);
}

void HelloTriangleApplication::createTextureImageView() {
    m_textureImageView =
        createImageView(m_textureImage.image, vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor, m_mipLevels);
}

vk::raii::ImageView HelloTriangleApplication::createImageView(vk::Image image, vk::Format format,
                                                              vk::ImageAspectFlags aspectFlags, uint32_t mipLevels) {
    vk::ImageViewCreateInfo viewInfo{
        .image = image,
        .viewType = vk::ImageViewType::e2D,
        .format = format,
        .subresourceRange =
            {
                .aspectMask = aspectFlags,
                .baseMipLevel = 0,
                .levelCount = mipLevels,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };
    return m_device.createImageView(viewInfo);
}

void HelloTriangleApplication::createTextureSampler() {
    auto properties = m_physicalDevice.getProperties();

    vk::SamplerCreateInfo samplerInfo{
        .magFilter = vk::Filter::eLinear,
        .minFilter = vk::Filter::eLinear,
        .mipmapMode = vk::SamplerMipmapMode::eLinear,
        .addressModeU = vk::SamplerAddressMode::eRepeat,
        .addressModeV = vk::SamplerAddressMode::eRepeat,
        .addressModeW = vk::SamplerAddressMode::eRepeat,
        .mipLodBias = 0.0f,
        .anisotropyEnable = vk::True,
        .maxAnisotropy = properties.limits.maxSamplerAnisotropy,
        .compareEnable = vk::False,
        .compareOp = vk::CompareOp::eAlways,
        .minLod = 0.0f,
        .maxLod = static_cast<float>(m_mipLevels),
        .borderColor = vk::BorderColor::eIntOpaqueBlack,
        .unnormalizedCoordinates = vk::False,
    };

    m_textureSampler = m_device.createSampler(samplerInfo);
}

vk::Format HelloTriangleApplication::findDepthFormat() {
    return findSupportedFormat({vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint},
                               vk::ImageTiling::eOptimal, vk::FormatFeatureFlagBits::eDepthStencilAttachment);
}

void HelloTriangleApplication::createDepthResources() {
    auto depthFormat = findDepthFormat();
    m_depthImage =
        createImage(m_swapChainExtent.width, m_swapChainExtent.height, 1, depthFormat, vk::ImageTiling::eOptimal,
                    vk::ImageUsageFlagBits::eDepthStencilAttachment, vk::MemoryPropertyFlagBits::eDeviceLocal);
    m_depthImageView = createImageView(m_depthImage.image, depthFormat, vk::ImageAspectFlagBits::eDepth, 1);

    transitionImageLayout(m_depthImage.image, depthFormat, vk::ImageLayout::eUndefined,
                          vk::ImageLayout::eDepthStencilAttachmentOptimal, 1);
}

vk::Format HelloTriangleApplication::findSupportedFormat(vk::ArrayProxy<const vk::Format> candidates,
                                                         vk::ImageTiling tiling,
                                                         vk::FormatFeatureFlags features) const {
    for (auto format : candidates) {
        auto properties = m_physicalDevice.getFormatProperties(format);
        if (tiling == vk::ImageTiling::eLinear && (properties.linearTilingFeatures & features) == features) {
            return format;
        } else if (tiling == vk::ImageTiling::eOptimal && (properties.optimalTilingFeatures & features) == features) {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported format!");
}

void HelloTriangleApplication::loadModel() {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, MODEL_PATH)) {
        throw std::runtime_error(warn + err);
    }

    // stores the index in the vertices member variable of every unique vertex
    std::unordered_map<Vertex, uint32_t> uniqueVertices{};

    for (const auto& shape : shapes) {
        for (const auto& index : shape.mesh.indices) {
            Vertex vertex{
                .pos = {attrib.vertices[3 * index.vertex_index + 0], attrib.vertices[3 * index.vertex_index + 1],
                        attrib.vertices[3 * index.vertex_index + 2]},
                .color = {1.0f, 1.0f, 1.0f},
                .texCoord = {attrib.texcoords[2 * index.texcoord_index + 0],
                             1.0f - attrib.texcoords[2 * index.texcoord_index + 1]},
            };

            if (uniqueVertices.count(vertex) == 0) {
                uniqueVertices[vertex] = static_cast<uint32_t>(vertices.size());
                vertices.push_back(vertex);
            }

            vertexIndices.push_back(uniqueVertices[vertex]);
        }
    }
}

void HelloTriangleApplication::initGUI() {
    // Moved the context creation into the constructor, so i can make the io a
    // member ref variable
    // ImGui::CreateContext();
    // io = &ImGui::GetIO();

    // Setup fonts, style etc

    auto queueFamilyIndices = findQueueFamilies(m_physicalDevice);
    ImGui_ImplGlfw_InitForVulkan(m_window, true);
    ImGui_ImplVulkan_InitInfo initInfo{
        .ApiVersion = vk::ApiVersion14, // must match appInfo.apiVersion
        .Instance = *m_instance,
        .PhysicalDevice = *m_physicalDevice,
        .Device = *m_device,
        .QueueFamily = queueFamilyIndices.graphicsFamily.value(),
        .Queue = *m_graphicsQueue,
        //.DescriptorPool = m_descriptorPool,
        .DescriptorPoolSize = 16, // This causes ImGui to create and handle its own descriptor pool
        .MinImageCount = MAX_FRAMES_IN_FLIGHT,
        .ImageCount = MAX_FRAMES_IN_FLIGHT,
        .PipelineInfoMain =
            {
                .RenderPass = *m_renderPass,
                //.MSAASamples = , // adapted this when i implement MSAA
            },
        .CheckVkResultFn = [](auto result) { check_vk_result(static_cast<vk::Result>(result)); },
    };

    ImGui_ImplVulkan_Init(&initInfo);
}

HelloTriangleApplication::AllocatedImage HelloTriangleApplication::createImage(uint32_t width, uint32_t height,
                                                                               uint32_t mipLevels, vk::Format format,
                                                                               vk::ImageTiling tiling,
                                                                               vk::ImageUsageFlags usage,
                                                                               vk::MemoryPropertyFlags memProperties) {
    AllocatedImage image{};
    vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
        .format = format,
        .extent = {.width = width, .height = height, .depth = 1},
        .mipLevels = mipLevels,
        .arrayLayers = 1,
        .samples = vk::SampleCountFlagBits::e1,
        .tiling = tiling,
        .usage = usage,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined,
    };

    image.image = m_device.createImage(imageInfo);

    auto memoryRequirements = image.image.getMemoryRequirements();

    vk::MemoryAllocateInfo allocInfo{
        .allocationSize = memoryRequirements.size,
        .memoryTypeIndex = findMemoryType(memoryRequirements.memoryTypeBits, memProperties),
    };

    image.memory = m_device.allocateMemory(allocInfo);
    image.image.bindMemory(image.memory, 0);
    return image;
}

void HelloTriangleApplication::copyBufferToImage(vk::Buffer buffer, vk::Image image, uint32_t width, uint32_t height) {
    auto cmd = beginSingleTimeCommands();

    vk::BufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor,
                             .mipLevel = 0,
                             .baseArrayLayer = 0,
                             .layerCount = 1},
        .imageOffset = {0, 0, 0},
        .imageExtent = {width, height, 1},
    };
    cmd.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
    endSingleTimeCommands(cmd);
}

/// \brief
/// Takes the original texture image and generates mipmaps for it. Initial
/// layout must be DST_OPTIMAL Image Layouts get transitioned from DST - SRC &
/// blit new mipmap from it - SHADER_READ_ONLY The newly blitted image has a DST
/// optimal layout and gets used as the image in the next loop iteration
/// \param image Original image to be blited
/// \param texWidth width of image
/// \param texHeight height of image
/// \param mipLevels Amount of MipLevels that will be generated
void HelloTriangleApplication::generateMipmaps(vk::Image image, vk::Format imageFormat, int32_t texWidth,
                                               int32_t texHeight, uint32_t mipLevels) {
    // Check if image format supports linear blitting

    if (!(m_physicalDevice.getFormatProperties(imageFormat).optimalTilingFeatures &
          vk::FormatFeatureFlagBits::eSampledImageFilterLinear)) {
        throw std::runtime_error("texture image format does not support linear blitting!");
    }

    auto cmd = beginSingleTimeCommands();

    int32_t mipWidth = texWidth;
    int32_t mipHeight = texHeight;

    for (uint32_t i = 1; i < mipLevels; i++) {
        transitionImage(cmd, image,
                        {
                            .oldLayout = vk::ImageLayout::eTransferDstOptimal,
                            .newLayout = vk::ImageLayout::eTransferSrcOptimal,
                            .srcStage = vk::PipelineStageFlagBits2::eAllTransfer,
                            .srcAccess = vk::AccessFlagBits2::eTransferWrite,
                            .dstStage = vk::PipelineStageFlagBits2::eBlit,
                            .dstAccess = vk::AccessFlagBits2::eTransferRead,
                            .baseMipLevel = i - 1,
                        });

        vk::ImageBlit blit{
            .srcSubresource =
                {
                    .aspectMask = vk::ImageAspectFlagBits::eColor,
                    .mipLevel = i - 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .srcOffsets = {{vk::Offset3D{.x = 0, .y = 0, .z = 0}, vk::Offset3D{.x = mipWidth, .y = mipHeight, .z = 1}}},
            .dstSubresource =
                {
                    .aspectMask = vk::ImageAspectFlagBits::eColor,
                    .mipLevel = i,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .dstOffsets =
                {
                    {
                        vk::Offset3D{.x = 0, .y = 0, .z = 0},
                        vk::Offset3D{
                            .x = mipWidth > 1 ? mipWidth / 2 : 1,
                            .y = mipHeight > 1 ? mipHeight / 2 : 1,
                            .z = 1,
                        },
                    },
                },
        };
        cmd.blitImage(image, vk::ImageLayout::eTransferSrcOptimal, image, vk::ImageLayout::eTransferDstOptimal, blit,
                      vk::Filter::eLinear);

        transitionImage(cmd, image,
                        {
                            .oldLayout = vk::ImageLayout::eTransferSrcOptimal,
                            .newLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
                            .srcStage = vk::PipelineStageFlagBits2::eBlit,
                            .srcAccess = vk::AccessFlagBits2::eNone,
                            .dstStage = vk::PipelineStageFlagBits2::eFragmentShader,
                            .dstAccess = vk::AccessFlagBits2::eShaderSampledRead,
                            .baseMipLevel = i - 1,
                        });

        if (mipWidth > 1) {
            mipWidth /= 2;
        }
        if (mipHeight > 1) {
            mipHeight /= 2;
        }
    }

    transitionImage(cmd, image,
                    {
                        .oldLayout = vk::ImageLayout::eTransferDstOptimal,
                        .newLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
                        .srcStage = vk::PipelineStageFlagBits2::eAllTransfer,
                        .srcAccess = vk::AccessFlagBits2::eTransferWrite,
                        .dstStage = vk::PipelineStageFlagBits2::eFragmentShader,
                        .dstAccess = vk::AccessFlagBits2::eShaderSampledRead,
                        .baseMipLevel = mipLevels - 1,
                    });

    endSingleTimeCommands(cmd);
}
