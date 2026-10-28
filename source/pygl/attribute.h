#ifndef JORA_PYGL_ATTRIBUTE_H
#define JORA_PYGL_ATTRIBUTE_H

#include <common.h>

typedef enum {
    pyglAttrType_Float16 = GL_HALF_FLOAT,
    pyglAttrType_Float32 = GL_FLOAT,
    pyglAttrType_Float64 = GL_DOUBLE,
    pyglAttrType_Int8    = GL_BYTE,
    pyglAttrType_UInt8   = GL_UNSIGNED_BYTE,
    pyglAttrType_Int16   = GL_SHORT,
    pyglAttrType_UInt16  = GL_UNSIGNED_SHORT,
    pyglAttrType_Int32   = GL_INT,
    pyglAttrType_UInt32  = GL_UNSIGNED_INT,
    pyglAttrType_UInt64  = GL_UNSIGNED_INT64_ARB,
} pyglAttributeType;

// One field of a packed record: `size` values of `type`, laid without padding.
typedef struct {
    PyObject_HEAD

    PyObject*         name;
    pyglAttributeType type;
    int               size;
    bool              normalize;
    bool              remap;
} pyglAttribute;

PyObject*  pyglAttribute_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void       pyglAttribute_Del(PyObject* self);
PyObject*  pyglAttribute_GetStride(PyObject* self, void* closure);
PyObject*  pyglAttribute_Enable(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames);

size_t     pyglAttribute_TypeSize(pyglAttributeType type);
Py_ssize_t pyglAttribute_Stride(const pyglAttribute* attr);
int        pyglAttribute_Store(const pyglAttribute* attr, uint8_t* dst, PyObject* value);
PyObject*  pyglAttribute_Load(const pyglAttribute* attr, const uint8_t* src);

#endif
