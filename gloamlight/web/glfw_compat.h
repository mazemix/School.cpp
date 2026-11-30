/* Ubuntu's emscripten 3.1.6 GLFW shim predates two calls raylib 5.5 makes on the web.
   They only control optional window features, so no-op versions are fine. */
#ifndef GLFW_COMPAT_H
#define GLFW_COMPAT_H
typedef struct GLFWwindow GLFWwindow;
typedef void (*GlfwCompatScaleFun)(GLFWwindow*, float, float);
void glfwSetWindowAttrib(GLFWwindow* window, int attrib, int value);
GlfwCompatScaleFun glfwSetWindowContentScaleCallback(GLFWwindow* window, GlfwCompatScaleFun callback);
#endif
