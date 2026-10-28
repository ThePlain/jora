#ifndef JORA_PYGLFW_WINDOW_H
#define JORA_PYGLFW_WINDOW_H

#include <common.h>

// The window's callbacks, one slot each; GLFW calls one trampoline per kind, which finds the window
// through its user pointer.
enum {
    PYGLFW_POS,
    PYGLFW_SIZE,
    PYGLFW_CLOSE,
    PYGLFW_REFRESH,
    PYGLFW_FOCUS,
    PYGLFW_ICONIFY,
    PYGLFW_MAXIMIZE,
    PYGLFW_FRAMEBUFFER_SIZE,
    PYGLFW_CONTENT_SCALE,
    PYGLFW_KEY,
    PYGLFW_CHAR,
    PYGLFW_MOUSE_BUTTON,
    PYGLFW_CURSOR_POS,
    PYGLFW_CURSOR_ENTER,
    PYGLFW_SCROLL,
    PYGLFW_DROP,
    PYGLFW_CALLBACKS,
};

// A GLFWwindow, owned: destroy() or the object's end destroys it. The handle's user pointer is the
// object (borrowed: cleared before the handle goes).
typedef struct pyglfwWindow {
    PyObject_HEAD

    GLFWwindow*          handle;
    PyObject*            callbacks[PYGLFW_CALLBACKS];
    PyObject*            cursor;      // the Cursor set, kept alive while set
    struct pyglfwWindow* prev;        // every live window, for terminate()
    struct pyglfwWindow* next;
} pyglfwWindow;

extern PyMethodDef pyglfw_WindowFunctions[];

#endif
