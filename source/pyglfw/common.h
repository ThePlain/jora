#ifndef JORA_PYGLFW_COMMON_H
#define JORA_PYGLFW_COMMON_H

#include <args.h>
#include <jora_math.h>

// jora.glfw follows GLFW 3.4's API: handles become objects (Window, Monitor, Cursor), functions that
// belong to no handle stay module functions, factories included (create_window, get_monitors, ...).
//
// Errors: GLFW reports through its error callback; every wrapper checks after its GLFW calls and
// raises jora.glfw.Error (code in .code). Callbacks run inside GLFW calls: an exception one raises is
// kept and raised by the wrapper that made the call (poll_events, set_size, ...); a second one while
// the first waits goes to sys.unraisablehook.

extern const joraMathAPI* pyglfw_Math;
extern PyObject*          pyglfw_Error;

extern PyTypeObject* pyglfwWindow_Type;
extern PyTypeObject* pyglfwMonitor_Type;
extern PyTypeObject* pyglfwCursor_Type;
extern PyTypeObject* pyglfwVideoMode_Type;

void pyglfw_OnError(int code, const char* description);
int  pyglfw_Check(void);
PyObject* pyglfw_Done(void);
void pyglfw_Defer(PyObject* callable);
void pyglfw_Invoke(PyObject* callable, PyObject* args);

PyObject* pyglfw_IVec2(int x, int y);
PyObject* pyglfw_IVec4(int x, int y, int z, int w);
PyObject* pyglfw_IRect(int x, int y, int w, int h);
PyObject* pyglfw_FVec2(double x, double y);
int       pyglfw_Pair(PyObject* value, int* a, int* b);
int       pyglfw_Image(PyObject* value, GLFWimage* image, Py_buffer* pixels);
void      pyglfw_Free(PyObject* self);

int pyglfwWindow_Define(PyObject* module);
int pyglfwMonitor_Define(PyObject* module);
int pyglfwCursor_Define(PyObject* module);

// What terminate() must forget: every live window and cursor, and the monitors GLFW handed out.
void pyglfwWindow_Forget(void);
void pyglfwCursor_Forget(void);
void pyglfwMonitor_Forget(void);

PyObject* pyglfwMonitor_From(GLFWmonitor* handle);
PyObject* pyglfwWindow_From(GLFWwindow* handle);
void      pyglfwMonitor_Install(void);

extern PyObject*   pyglfw_MonitorCallback;
extern PyObject*   pyglfw_JoystickCallback;
extern PyMethodDef pyglfw_JoystickMethods[];

#endif
