#include <attribute.h>

PyTypeObject* pyglAttribute_Type = NULL;

size_t pyglAttribute_TypeSize(pyglAttributeType type) {
    switch (type) {
        case pyglAttrType_Int8:    return 1;
        case pyglAttrType_UInt8:   return 1;
        case pyglAttrType_Float16: return 2;
        case pyglAttrType_Int16:   return 2;
        case pyglAttrType_UInt16:  return 2;
        case pyglAttrType_Float32: return 4;
        case pyglAttrType_Int32:   return 4;
        case pyglAttrType_UInt32:  return 4;
        case pyglAttrType_Float64: return 8;
        case pyglAttrType_UInt64:  return 8;
    }
    return 0;
}

Py_ssize_t pyglAttribute_Stride(const pyglAttribute* attr) {
    return (Py_ssize_t)pyglAttribute_TypeSize(attr->type) * attr->size;
}

// IEEE half <-> single, round to nearest even.
static uint16_t pygl_HalfFromFloat(float value) {
    uint32_t bits;
    memcpy(&bits, &value, 4);
    uint32_t sign     = (bits >> 16) & 0x8000u;
    uint32_t raw      = (bits >> 23) & 0xFFu;
    uint32_t mantissa = bits & 0x7FFFFFu;
    int32_t  exponent = (int32_t)raw - 127 + 15;
    if (raw == 0xFFu)
        return (uint16_t)(sign | 0x7C00u | (mantissa ? 0x200u : 0u));
    if (exponent >= 31)
        return (uint16_t)(sign | 0x7C00u);
    if (exponent <= 0) {
        if (exponent < -10)
            return (uint16_t)sign;
        mantissa |= 0x800000u;
        uint32_t shift = (uint32_t)(14 - exponent);
        uint32_t half  = mantissa >> shift;
        uint32_t rest  = mantissa & ((1u << shift) - 1u);
        uint32_t mid   = 1u << (shift - 1u);
        if (rest > mid || (rest == mid && (half & 1u)))
            ++half;
        return (uint16_t)(sign | half);
    }
    uint32_t half = sign | ((uint32_t)exponent << 10) | (mantissa >> 13);
    uint32_t rest = mantissa & 0x1FFFu;
    if (rest > 0x1000u || (rest == 0x1000u && (half & 1u)))
        ++half;
    return (uint16_t)half;
}

static float pygl_FloatFromHalf(uint16_t half) {
    uint32_t sign     = (uint32_t)(half & 0x8000u) << 16;
    int32_t  exponent = (half >> 10) & 0x1F;
    uint32_t mantissa = half & 0x3FFu;
    uint32_t bits;
    if (exponent == 0 && mantissa == 0) {
        bits = sign;
    } else if (exponent == 0) {
        exponent = 1;
        while (!(mantissa & 0x400u)) {
            mantissa <<= 1;
            --exponent;
        }
        bits = sign | ((uint32_t)(exponent + 127 - 15) << 23) | ((mantissa & 0x3FFu) << 13);
    } else if (exponent == 31) {
        bits = sign | 0x7F800000u | (mantissa << 13);
    } else {
        bits = sign | ((uint32_t)(exponent + 127 - 15) << 23) | (mantissa << 13);
    }
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

static int pygl_StoreInteger(uint8_t* dst, PyObject* value, long long low, long long high, size_t width) {
    long long number = PyLong_AsLongLong(value);
    if (number == -1 && PyErr_Occurred())
        return -1;
    if (number < low || number > high) {
        PyErr_Format(PyExc_OverflowError, "%lld out of range [%lld, %lld]", number, low, high);
        return -1;
    }
    switch (width) {
        case 1: { int8_t  v = (int8_t)number;  memcpy(dst, &v, 1); break; }
        case 2: { int16_t v = (int16_t)number; memcpy(dst, &v, 2); break; }
        case 4: { int32_t v = (int32_t)number; memcpy(dst, &v, 4); break; }
    }
    return 0;
}

static int pygl_StoreScalar(pyglAttributeType type, uint8_t* dst, PyObject* value) {
    switch (type) {
        case pyglAttrType_Float16:
        case pyglAttrType_Float32:
        case pyglAttrType_Float64: {
            double number = PyFloat_AsDouble(value);
            if (number == -1.0 && PyErr_Occurred())
                return -1;
            if (type == pyglAttrType_Float64) {
                memcpy(dst, &number, 8);
            } else if (type == pyglAttrType_Float32) {
                float v = (float)number;
                memcpy(dst, &v, 4);
            } else {
                uint16_t v = pygl_HalfFromFloat((float)number);
                memcpy(dst, &v, 2);
            }
            return 0;
        }
        case pyglAttrType_Int8:   return pygl_StoreInteger(dst, value, INT8_MIN,  INT8_MAX,   1);
        case pyglAttrType_UInt8:  return pygl_StoreInteger(dst, value, 0,         UINT8_MAX,  1);
        case pyglAttrType_Int16:  return pygl_StoreInteger(dst, value, INT16_MIN, INT16_MAX,  2);
        case pyglAttrType_UInt16: return pygl_StoreInteger(dst, value, 0,         UINT16_MAX, 2);
        case pyglAttrType_Int32:  return pygl_StoreInteger(dst, value, INT32_MIN, INT32_MAX,  4);
        case pyglAttrType_UInt32: return pygl_StoreInteger(dst, value, 0,         UINT32_MAX, 4);
        case pyglAttrType_UInt64: {
            PyObject* index = PyNumber_Index(value);
            if (!index)
                return -1;
            unsigned long long number = PyLong_AsUnsignedLongLong(index);
            Py_DECREF(index);
            if (number == (unsigned long long)-1 && PyErr_Occurred())
                return -1;
            memcpy(dst, &number, 8);
            return 0;
        }
    }
    PyErr_SetString(PyExc_RuntimeError, "invalid attribute type");
    return -1;
}

static PyObject* pygl_LoadScalar(pyglAttributeType type, const uint8_t* src) {
    switch (type) {
        case pyglAttrType_Float16: { uint16_t v; memcpy(&v, src, 2); return PyFloat_FromDouble(pygl_FloatFromHalf(v)); }
        case pyglAttrType_Float32: { float    v; memcpy(&v, src, 4); return PyFloat_FromDouble(v); }
        case pyglAttrType_Float64: { double   v; memcpy(&v, src, 8); return PyFloat_FromDouble(v); }
        case pyglAttrType_Int8:    { int8_t   v; memcpy(&v, src, 1); return PyLong_FromLong(v); }
        case pyglAttrType_UInt8:   { uint8_t  v; memcpy(&v, src, 1); return PyLong_FromLong(v); }
        case pyglAttrType_Int16:   { int16_t  v; memcpy(&v, src, 2); return PyLong_FromLong(v); }
        case pyglAttrType_UInt16:  { uint16_t v; memcpy(&v, src, 2); return PyLong_FromLong(v); }
        case pyglAttrType_Int32:   { int32_t  v; memcpy(&v, src, 4); return PyLong_FromLong(v); }
        case pyglAttrType_UInt32:  { uint32_t v; memcpy(&v, src, 4); return PyLong_FromUnsignedLong(v); }
        case pyglAttrType_UInt64:  { uint64_t v; memcpy(&v, src, 8); return PyLong_FromUnsignedLongLong(v); }
    }
    PyErr_SetString(PyExc_RuntimeError, "invalid attribute type");
    return NULL;
}

// A field takes a number (size 1), a sequence of `size` numbers, or any bytes-like object of
// exactly its stride, copied raw. Nothing is written unless the whole value converts.
int pyglAttribute_Store(const pyglAttribute* attr, uint8_t* dst, PyObject* value) {
    Py_ssize_t stride = pyglAttribute_Stride(attr);
    size_t     width  = pyglAttribute_TypeSize(attr->type);

    if (attr->size == 1 && !PyUnicode_Check(value) && !PyBytes_Check(value) && PyNumber_Check(value)) {
        uint8_t scratch[8];
        if (pygl_StoreScalar(attr->type, scratch, value) < 0)
            return -1;
        memcpy(dst, scratch, width);
        return 0;
    }

    if (PyObject_CheckBuffer(value)) {
        Py_buffer view;
        if (PyObject_GetBuffer(value, &view, PyBUF_SIMPLE) < 0)
            return -1;
        if (view.len != stride) {
            PyErr_Format(PyExc_ValueError, "field %R takes %zd bytes, got %zd", attr->name, stride, view.len);
            PyBuffer_Release(&view);
            return -1;
        }
        memcpy(dst, view.buf, (size_t)stride);
        PyBuffer_Release(&view);
        return 0;
    }

    if (PyUnicode_Check(value) || !PySequence_Check(value)) {
        PyErr_Format(PyExc_TypeError, "field %R takes %d numbers, got %s", attr->name, attr->size, PyUnicode_Check(value) ? "a str" : "no sequence");
        return -1;
    }
    Py_ssize_t count = PySequence_Size(value);
    if (count < 0)
        return -1;
    if (count != attr->size) {
        PyErr_Format(PyExc_ValueError, "field %R takes %d numbers, got %zd", attr->name, attr->size, count);
        return -1;
    }

    uint8_t  local[256];
    uint8_t* scratch = stride <= (Py_ssize_t)sizeof(local) ? local : PyMem_Malloc((size_t)stride);
    if (!scratch)
        return PyErr_NoMemory(), -1;
    int result = 0;
    for (Py_ssize_t i = 0; i < count && result == 0; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item) {
            result = -1;
            break;
        }
        result = pygl_StoreScalar(attr->type, scratch + (size_t)i * width, item);
        Py_DECREF(item);
    }
    if (result == 0)
        memcpy(dst, scratch, (size_t)stride);
    if (scratch != local)
        PyMem_Free(scratch);
    return result;
}

// A number for size 1, else a tuple.
PyObject* pyglAttribute_Load(const pyglAttribute* attr, const uint8_t* src) {
    size_t width = pyglAttribute_TypeSize(attr->type);
    if (attr->size == 1)
        return pygl_LoadScalar(attr->type, src);
    PyObject* result = PyTuple_New(attr->size);
    if (!result)
        return NULL;
    for (int i = 0; i < attr->size; ++i) {
        PyObject* item = pygl_LoadScalar(attr->type, src + (size_t)i * width);
        if (!item) {
            Py_DECREF(result);
            return NULL;
        }
        PyTuple_SetItem(result, i, item);
    }
    return result;
}

PyObject* pyglAttribute_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"name", "type", "size", "normalize", "remap", NULL};
    PyObject* name      = NULL;
    int       attr_type = 0;
    int       size      = 1;
    int       normalize = 0;
    int       remap     = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "Ui|ipp:Attribute", keywords, &name, &attr_type, &size, &normalize, &remap))
        return NULL;
    if (!pyglAttribute_TypeSize((pyglAttributeType)attr_type)) {
        PyErr_Format(PyExc_ValueError, "invalid attribute type 0x%X", attr_type);
        return NULL;
    }
    if (size < 1) {
        PyErr_SetString(PyExc_ValueError, "attribute size must be at least one");
        return NULL;
    }

    allocfunc      alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglAttribute* self  = (pyglAttribute*)alloc(type, 0);
    if (!self)
        return NULL;
    self->name      = Py_NewRef(name);
    self->type      = (pyglAttributeType)attr_type;
    self->size      = size;
    self->normalize = normalize != 0;
    self->remap     = remap != 0;
    return (PyObject*)self;
}

void pyglAttribute_Del(PyObject* self) {
    Py_CLEAR(((pyglAttribute*)self)->name);
    pygl_Free(self);
}

PyObject* pyglAttribute_GetStride(PyObject* self, void* closure) {
    return PyLong_FromSsize_t(pyglAttribute_Stride((pyglAttribute*)self));
}

static PyObject* pyglAttribute_Repr(PyObject* self) {
    pyglAttribute* attr = (pyglAttribute*)self;
    return PyUnicode_FromFormat("Attribute(name=%R, type=0x%X, size=%d, normalize=%s, remap=%s)",
        attr->name, (unsigned)attr->type, attr->size, attr->normalize ? "True" : "False", attr->remap ? "True" : "False");
}

static PyObject* pyglAttribute_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !PyObject_TypeCheck(other, pyglAttribute_Type))
        Py_RETURN_NOTIMPLEMENTED;
    pyglAttribute* a = (pyglAttribute*)self;
    pyglAttribute* b = (pyglAttribute*)other;
    int same = PyObject_RichCompareBool(a->name, b->name, Py_EQ);
    if (same < 0)
        return NULL;
    same = same && a->type == b->type && a->size == b->size && a->normalize == b->normalize && a->remap == b->remap;
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// Wires the attribute into a vertex array: integer formats unless `remap` (to float), a uint64 as
// two uints, floats always as floats.
PyObject* pyglAttribute_Enable(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"array", "binding", "divisor", "index", "offset", NULL};
    PyObject*    given[5];
    unsigned int array = 0, binding = 0, divisor = 0, index = 0, offset = 0;
    if (jora_Arguments("enable", args, nargs, kwnames, keywords, 5, given) < 0 || jora_UInt(given[0], &array) < 0 ||
        jora_UInt(given[1], &binding) < 0 || jora_UInt(given[2], &divisor) < 0 || jora_UInt(given[3], &index) < 0 ||
        jora_UInt(given[4], &offset) < 0)
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    pyglAttribute* attr = (pyglAttribute*)self;
    if (attr->size > 4) {
        PyErr_Format(PyExc_ValueError, "vertex attribute %R has %d components, at most 4", attr->name, attr->size);
        return NULL;
    }

    glEnableVertexArrayAttrib(array, index);
    glVertexArrayAttribBinding(array, index, binding);
    glVertexArrayBindingDivisor(array, binding, divisor);
    switch (attr->type) {
        case pyglAttrType_Int8:
        case pyglAttrType_UInt8:
        case pyglAttrType_Int16:
        case pyglAttrType_UInt16:
        case pyglAttrType_Int32:
        case pyglAttrType_UInt32:
            if (attr->remap)
                glVertexArrayAttribFormat(array, index, attr->size, attr->type, attr->normalize, offset);
            else
                glVertexArrayAttribIFormat(array, index, attr->size, attr->type, offset);
            break;
        case pyglAttrType_UInt64:
            if (attr->remap || attr->size != 1) {
                PyErr_SetString(PyExc_ValueError, "a uint64 attribute is one integer, never remapped");
                return NULL;
            }
            glVertexArrayAttribIFormat(array, index, 2, GL_UNSIGNED_INT, offset);
            break;
        case pyglAttrType_Float16:
        case pyglAttrType_Float32:
        case pyglAttrType_Float64:
            glVertexArrayAttribFormat(array, index, attr->size, attr->type, attr->normalize, offset);
            break;
    }
    Py_RETURN_NONE;
}

static PyMemberDef pyglAttribute_Members[] = {
    {"name",      Py_T_OBJECT_EX, offsetof(pyglAttribute, name),      Py_READONLY, NULL},
    {"type",      Py_T_INT,       offsetof(pyglAttribute, type),      Py_READONLY, NULL},
    {"size",      Py_T_INT,       offsetof(pyglAttribute, size),      Py_READONLY, NULL},
    {"normalize", Py_T_BOOL,      offsetof(pyglAttribute, normalize), Py_READONLY, NULL},
    {"remap",     Py_T_BOOL,      offsetof(pyglAttribute, remap),     Py_READONLY, NULL},
    {NULL},
};

static PyGetSetDef pyglAttribute_GetSet[] = {
    {"stride", pyglAttribute_GetStride, NULL, "bytes the field takes in a record", NULL},
    {NULL},
};

static PyMethodDef pyglAttribute_Methods[] = {
    {"enable", (PyCFunction)(void (*)(void))pyglAttribute_Enable, METH_FASTCALL | METH_KEYWORDS, "enable(array, binding, divisor, index, offset)"},
    {NULL},
};

static PyType_Slot pyglAttribute_Slots[] = {
    {Py_tp_new,         pyglAttribute_New},
    {Py_tp_dealloc,     pyglAttribute_Del},
    {Py_tp_repr,        pyglAttribute_Repr},
    {Py_tp_richcompare, pyglAttribute_Compare},
    {Py_tp_members,     pyglAttribute_Members},
    {Py_tp_getset,      pyglAttribute_GetSet},
    {Py_tp_methods,     pyglAttribute_Methods},
    {Py_tp_doc,         "Attribute(name, type, size=1, normalize=False, remap=False): one packed record field."},
    {0, NULL},
};

static PyType_Spec pyglAttribute_Spec = {
    .name      = "jora.gl.Attribute",
    .basicsize = sizeof(pyglAttribute),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglAttribute_Slots,
};

int pyglAttribute_Define(PyObject* module) {
    if (!pyglAttribute_Type)
        pyglAttribute_Type = (PyTypeObject*)PyType_FromSpec(&pyglAttribute_Spec);
    if (!pyglAttribute_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Attribute", (PyObject*)pyglAttribute_Type);
}
