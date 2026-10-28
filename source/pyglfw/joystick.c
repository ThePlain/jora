#include <common.h>

// Joysticks and gamepads are numbers (JOYSTICK_1 ... JOYSTICK_LAST), as in GLFW: plain functions.

PyObject* pyglfw_JoystickCallback = NULL;

#define PYGLFW_FAST (PyCFunction)(void (*)(void))

static void pyglfw_OnJoystick(int jid, int event) {
    PyGILState_STATE gil = PyGILState_Ensure();
    if (pyglfw_JoystickCallback) {
        PyObject* callable = Py_NewRef(pyglfw_JoystickCallback);
        pyglfw_Invoke(callable, Py_BuildValue("(ii)", jid, event));
        Py_DECREF(callable);
    }
    PyGILState_Release(gil);
}

void pyglfw_JoystickInstall(void) {
    glfwSetJoystickCallback(pyglfw_OnJoystick);
}

static int pyglfw_Jid(PyObject* argument, int* jid) {
    return jora_Int(argument, jid);
}

static PyObject* pyglfw_JoystickPresent(PyObject* module, PyObject* argument) {
    int jid = 0;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    int present = glfwJoystickPresent(jid);
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(present);
}

static PyObject* pyglfw_JoystickIsGamepad(PyObject* module, PyObject* argument) {
    int jid = 0;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    int gamepad = glfwJoystickIsGamepad(jid);
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(gamepad);
}

// Axes as a tuple of float in [-1, 1], None when the joystick is not there.
static PyObject* pyglfw_GetJoystickAxes(PyObject* module, PyObject* argument) {
    int jid = 0, count = 0;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    const float* axes = glfwGetJoystickAxes(jid, &count);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!axes)
        Py_RETURN_NONE;
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i) {
        PyObject* axis = PyFloat_FromDouble(axes[i]);
        if (!axis)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, axis);
    }
    return result;
}

// Buttons (PRESS | RELEASE) or hats (HAT_* bits) as a tuple of int, None when not there.
static PyObject* pyglfw_Bytes(const unsigned char* states, int count) {
    if (!states)
        Py_RETURN_NONE;
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i) {
        PyObject* state = PyLong_FromLong(states[i]);
        if (!state)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, state);
    }
    return result;
}

static PyObject* pyglfw_GetJoystickButtons(PyObject* module, PyObject* argument) {
    int jid = 0, count = 0;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    const unsigned char* buttons = glfwGetJoystickButtons(jid, &count);
    return pyglfw_Check() < 0 ? NULL : pyglfw_Bytes(buttons, count);
}

static PyObject* pyglfw_GetJoystickHats(PyObject* module, PyObject* argument) {
    int jid = 0, count = 0;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    const unsigned char* hats = glfwGetJoystickHats(jid, &count);
    return pyglfw_Check() < 0 ? NULL : pyglfw_Bytes(hats, count);
}

static PyObject* pyglfw_Text(const char* text) {
    if (pyglfw_Check() < 0)
        return NULL;
    if (!text)
        Py_RETURN_NONE;
    return PyUnicode_FromString(text);
}

#define PYGLFW_TEXT(Name, call)                                    \
    static PyObject* Name(PyObject* module, PyObject* argument) {  \
        int jid = 0;                                               \
        if (pyglfw_Jid(argument, &jid) < 0)                        \
            return NULL;                                           \
        return pyglfw_Text(call(jid));                             \
    }

PYGLFW_TEXT(pyglfw_GetJoystickName, glfwGetJoystickName)
PYGLFW_TEXT(pyglfw_GetJoystickGUID, glfwGetJoystickGUID)
PYGLFW_TEXT(pyglfw_GetGamepadName,  glfwGetGamepadName)

// (buttons, axes) of a gamepad: 15 PRESS | RELEASE, 6 floats; None when it is not one.
static PyObject* pyglfw_GetGamepadState(PyObject* module, PyObject* argument) {
    int             jid = 0;
    GLFWgamepadstate state;
    if (pyglfw_Jid(argument, &jid) < 0)
        return NULL;
    int ok = glfwGetGamepadState(jid, &state);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!ok)
        Py_RETURN_NONE;
    PyObject* buttons = pyglfw_Bytes(state.buttons, GLFW_GAMEPAD_BUTTON_LAST + 1);
    PyObject* axes    = PyTuple_New(GLFW_GAMEPAD_AXIS_LAST + 1);
    for (int i = 0; axes && i <= GLFW_GAMEPAD_AXIS_LAST; ++i) {
        PyObject* axis = PyFloat_FromDouble(state.axes[i]);
        if (!axis)
            Py_CLEAR(axes);
        else
            PyTuple_SetItem(axes, i, axis);
    }
    if (!buttons || !axes) {
        Py_XDECREF(buttons);
        Py_XDECREF(axes);
        return NULL;
    }
    return Py_BuildValue("(NN)", buttons, axes);
}

static PyObject* pyglfw_UpdateGamepadMappings(PyObject* module, PyObject* argument) {
    const char* mappings = PyUnicode_AsUTF8AndSize(argument, NULL);
    if (!mappings)
        return NULL;
    int ok = glfwUpdateGamepadMappings(mappings);
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(ok);
}

// set_joystick_callback(callable(jid, event) | None) -> the previous one
static PyObject* pyglfw_SetJoystickCallback(PyObject* module, PyObject* callable) {
    if (callable != Py_None && !PyCallable_Check(callable)) {
        PyErr_SetString(PyExc_TypeError, "a callback is a callable or None");
        return NULL;
    }
    PyObject* previous      = pyglfw_JoystickCallback;
    pyglfw_JoystickCallback = callable != Py_None ? Py_NewRef(callable) : NULL;
    return previous ? previous : Py_NewRef(Py_None);
}

PyMethodDef pyglfw_JoystickMethods[] = {
    {"joystick_present",        pyglfw_JoystickPresent,       METH_O, "joystick_present(jid) -> bool"},
    {"joystick_is_gamepad",     pyglfw_JoystickIsGamepad,     METH_O, "joystick_is_gamepad(jid) -> bool"},
    {"get_joystick_axes",       pyglfw_GetJoystickAxes,       METH_O, "get_joystick_axes(jid) -> tuple of float | None"},
    {"get_joystick_buttons",    pyglfw_GetJoystickButtons,    METH_O, "get_joystick_buttons(jid) -> tuple of int | None"},
    {"get_joystick_hats",       pyglfw_GetJoystickHats,       METH_O, "get_joystick_hats(jid) -> tuple of int | None"},
    {"get_joystick_name",       pyglfw_GetJoystickName,       METH_O, "get_joystick_name(jid) -> str | None"},
    {"get_joystick_guid",       pyglfw_GetJoystickGUID,       METH_O, "get_joystick_guid(jid) -> str | None"},
    {"get_gamepad_name",        pyglfw_GetGamepadName,        METH_O, "get_gamepad_name(jid) -> str | None"},
    {"get_gamepad_state",       pyglfw_GetGamepadState,       METH_O, "get_gamepad_state(jid) -> (buttons, axes) | None"},
    {"update_gamepad_mappings", pyglfw_UpdateGamepadMappings, METH_O, "update_gamepad_mappings(text) -> bool"},
    {"set_joystick_callback",   pyglfw_SetJoystickCallback,   METH_O, "set_joystick_callback(callable(jid, event) | None) -> previous"},
    {NULL},
};
