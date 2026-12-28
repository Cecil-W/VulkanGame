module;

#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

export module glfw;

// Functions and types. Add more here as you need them.
export {
	using ::GLFWwindow;
	using ::GLFWmonitor;

	using ::glfwInit;
	using ::glfwTerminate;
	using ::glfwWindowHint;
	using ::glfwCreateWindow;
	using ::glfwDestroyWindow;
	using ::glfwWindowShouldClose;
	using ::glfwSetWindowShouldClose;
	using ::glfwSetWindowUserPointer;
	using ::glfwGetWindowUserPointer;
	using ::glfwSetFramebufferSizeCallback;
	using ::glfwSetKeyCallback;
	using ::glfwGetFramebufferSize;
	using ::glfwPollEvents;
	using ::glfwWaitEvents;
	using ::glfwGetRequiredInstanceExtensions;
	using ::glfwCreateWindowSurface;
}

// Macros cannot be exported from a module, so the constants are re-exported as
// constexpr variables with the same names: capture each value, drop the macro,
// then declare the exported variable.
#define GLFW_MODULE_CONSTANTS(X) \
	X(GLFW_TRUE)                 \
	X(GLFW_FALSE)                \
	X(GLFW_PRESS)                \
	X(GLFW_RELEASE)              \
	X(GLFW_REPEAT)               \
	X(GLFW_CLIENT_API)           \
	X(GLFW_NO_API)               \
	X(GLFW_RESIZABLE)            \
	X(GLFW_KEY_UNKNOWN)          \
	X(GLFW_KEY_ESCAPE)           \
	X(GLFW_KEY_LEFT)             \
	X(GLFW_KEY_RIGHT)            \
	X(GLFW_KEY_UP)               \
	X(GLFW_KEY_DOWN)

namespace glfw_detail {
#define X(name) inline constexpr int name##_value = name;
	GLFW_MODULE_CONSTANTS(X)
#undef X
}

#undef GLFW_TRUE
#undef GLFW_FALSE
#undef GLFW_PRESS
#undef GLFW_RELEASE
#undef GLFW_REPEAT
#undef GLFW_CLIENT_API
#undef GLFW_NO_API
#undef GLFW_RESIZABLE
#undef GLFW_KEY_UNKNOWN
#undef GLFW_KEY_ESCAPE
#undef GLFW_KEY_LEFT
#undef GLFW_KEY_RIGHT
#undef GLFW_KEY_UP
#undef GLFW_KEY_DOWN

export {
#define X(name) inline constexpr int name = glfw_detail::name##_value;
	GLFW_MODULE_CONSTANTS(X)
#undef X
}
