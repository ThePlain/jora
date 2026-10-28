#ifndef JORA_PYGLFW_CURSOR_H
#define JORA_PYGLFW_CURSOR_H

#include <common.h>

// A GLFWcursor, owned: destroy() or the object's end destroys it.
typedef struct pyglfwCursor {
    PyObject_HEAD

    GLFWcursor*          handle;
    struct pyglfwCursor* prev;        // every live cursor, for terminate()
    struct pyglfwCursor* next;
} pyglfwCursor;

GLFWcursor* pyglfwCursor_Handle(PyObject* self);

extern PyMethodDef pyglfw_CursorFunctions[];

#endif
