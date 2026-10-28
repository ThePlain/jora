#ifndef JORA_PYGLFW_MONITOR_H
#define JORA_PYGLFW_MONITOR_H

#include <common.h>

// A GLFWmonitor, owned by GLFW: one object per monitor, kept in the monitor's user pointer (a strong
// reference, dropped when the monitor disconnects or GLFW terminates; the object then has no handle).
typedef struct {
    PyObject_HEAD

    GLFWmonitor* handle;
} pyglfwMonitor;

GLFWmonitor* pyglfwMonitor_Handle(PyObject* self);

extern PyMethodDef pyglfw_MonitorFunctions[];

#endif
