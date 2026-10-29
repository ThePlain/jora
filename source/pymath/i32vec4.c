#include <i32vec4.h>
#include <f32vec4.h>
#include <args.h>

PyTypeObject* pymathI32Vec4_Type = NULL;

static int pymathI32Vec4_InRange(int64_t value) {
    if (value < INT32_MIN || value > INT32_MAX) {
        PyErr_Format(PyExc_OverflowError, "%lld is out of the int32 range", (long long)value);
        return -1;
    }
    return 0;
}

PyObject* pymathI32Vec4_Make(int64_t x, int64_t y, int64_t z, int64_t w) {
    if (pymathI32Vec4_InRange(x) < 0 || pymathI32Vec4_InRange(y) < 0 || pymathI32Vec4_InRange(z) < 0 || pymathI32Vec4_InRange(w) < 0)
        return NULL;
    pymathI32Vec4* self = (pymathI32Vec4*)PyType_GenericAlloc(pymathI32Vec4_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (int32_t)x;
    self->v[1] = (int32_t)y;
    self->v[2] = (int32_t)z;
    self->v[3] = (int32_t)w;
    return (PyObject*)self;
}

static void pymathI32Vec4_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// Ints, or anything with __index__; a float is a TypeError.
static PyObject* pymathI32Vec4_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", "w", NULL};
    long long x = 0, y = 0, z = 0, w = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|LLLL:i32vec4", keywords, &x, &y, &z, &w))
        return NULL;
    return pymathI32Vec4_Make(x, y, z, w);
}

static PyObject* pymathI32Vec4_Repr(PyObject* self) {
    const int32_t* v = ((pymathI32Vec4*)self)->v;
    return PyUnicode_FromFormat("i32vec4(%d, %d, %d, %d)", (int)v[0], (int)v[1], (int)v[2], (int)v[3]);
}

static Py_ssize_t pymathI32Vec4_Length(PyObject* self) {
    return 4;
}

static PyObject* pymathI32Vec4_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyLong_FromLong(((pymathI32Vec4*)self)->v[index]);
}

static int pymathI32Vec4_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    long long number = PyLong_AsLongLong(value);
    if ((number == -1 && PyErr_Occurred()) || pymathI32Vec4_InRange(number) < 0)
        return -1;
    ((pymathI32Vec4*)self)->v[index] = (int32_t)number;
    return 0;
}

static const Py_ssize_t pymathI32Vec4_Shape[1] = {4};
static const Py_ssize_t pymathI32Vec4_Stride   = sizeof(int32_t);

static int pymathI32Vec4_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathI32Vec4*)self)->v;
    view->len        = sizeof(((pymathI32Vec4*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(int32_t);
    view->format     = (flags & PyBUF_FORMAT) ? "i" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathI32Vec4_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathI32Vec4_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathI32Vec4_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

// Equal by value, to its own type and to the float twin (as 1 == 1.0).
static PyObject* pymathI32Vec4_Compare(PyObject* self, PyObject* other, int op) {
    if (Py_IS_TYPE(other, pymathF32Vec4_Type))
        return pymathF32Vec4_Compare(other, self, op);
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathI32Vec4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const int32_t* a = ((pymathI32Vec4*)self)->v;
    const int32_t* b = ((pymathI32Vec4*)other)->v;
    bool same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// A float, the float twin or true division on either side: the result is the float twin's.
static bool pymathI32Vec4_Contagious(PyObject* left, PyObject* right) {
    return PyFloat_Check(left) || PyFloat_Check(right) || Py_IS_TYPE(left, pymathF32Vec4_Type) || Py_IS_TYPE(right, pymathF32Vec4_Type);
}

// An operand as 4 int64: 2 a vector, 1 an int32 (to every component), 0 anything else, -1 an error.
static int pymathI32Vec4_Operand(PyObject* value, int64_t* out) {
    if (Py_IS_TYPE(value, pymathI32Vec4_Type)) {
        const int32_t* v = ((pymathI32Vec4*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        out[2] = v[2];
        out[3] = v[3];
        return 2;
    }
    if (PyLong_Check(value)) {
        long long number = PyLong_AsLongLong(value);
        if ((number == -1 && PyErr_Occurred()) || pymathI32Vec4_InRange(number) < 0)
            return -1;
        out[0] = out[1] = out[2] = out[3] = number;
        return 1;
    }
    return 0;
}

static int pymathI32Vec4_Pair(PyObject* left, PyObject* right, int64_t* a, int64_t* b) {
    int l = pymathI32Vec4_Operand(left, a);
    int r = l > 0 ? pymathI32Vec4_Operand(right, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    return l && r && (l == 2 || r == 2);
}

static int pymathI32Vec4_NonZero(const int64_t* b) {
    if (b[0] == 0 || b[1] == 0 || b[2] == 0 || b[3] == 0) {
        PyErr_SetString(PyExc_ZeroDivisionError, "integer division or modulo by zero");
        return -1;
    }
    return 0;
}

// Python's floor division and modulo.
static int64_t pymathI32Vec4_FloorDivide(int64_t a, int64_t b) {
    int64_t q = a / b;
    return (a % b != 0) && ((a < 0) != (b < 0)) ? q - 1 : q;
}

static int64_t pymathI32Vec4_Modulo(int64_t a, int64_t b) {
    int64_t r = a % b;
    return r != 0 && ((r < 0) != (b < 0)) ? r + b : r;
}

static PyObject* pymathI32Vec4_Add(PyObject* left, PyObject* right) {
    if (pymathI32Vec4_Contagious(left, right))
        return pymathF32Vec4_Add(left, right);
    int64_t a[4], b[4];
    int     done = pymathI32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec4_Make(a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]);
}

static PyObject* pymathI32Vec4_Sub(PyObject* left, PyObject* right) {
    if (pymathI32Vec4_Contagious(left, right))
        return pymathF32Vec4_Sub(left, right);
    int64_t a[4], b[4];
    int     done = pymathI32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec4_Make(a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]);
}

static PyObject* pymathI32Vec4_Mul(PyObject* left, PyObject* right) {
    if (pymathI32Vec4_Contagious(left, right))
        return pymathF32Vec4_Mul(left, right);
    int64_t a[4], b[4];
    int     done = pymathI32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec4_Make(a[0] * b[0], a[1] * b[1], a[2] * b[2], a[3] * b[3]);
}

static PyObject* pymathI32Vec4_FloorDiv(PyObject* left, PyObject* right) {
    if (pymathI32Vec4_Contagious(left, right))
        return pymathF32Vec4_FloorDiv(left, right);
    int64_t a[4], b[4];
    int     done = pymathI32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec4_NonZero(b) < 0)
        return NULL;
    return pymathI32Vec4_Make(pymathI32Vec4_FloorDivide(a[0], b[0]), pymathI32Vec4_FloorDivide(a[1], b[1]), pymathI32Vec4_FloorDivide(a[2], b[2]), pymathI32Vec4_FloorDivide(a[3], b[3]));
}

static PyObject* pymathI32Vec4_Mod(PyObject* left, PyObject* right) {
    if (pymathI32Vec4_Contagious(left, right))
        return pymathF32Vec4_Mod(left, right);
    int64_t a[4], b[4];
    int     done = pymathI32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec4_NonZero(b) < 0)
        return NULL;
    return pymathI32Vec4_Make(pymathI32Vec4_Modulo(a[0], b[0]), pymathI32Vec4_Modulo(a[1], b[1]), pymathI32Vec4_Modulo(a[2], b[2]), pymathI32Vec4_Modulo(a[3], b[3]));
}

// True division always gives the float twin.
static PyObject* pymathI32Vec4_Div(PyObject* left, PyObject* right) {
    return pymathF32Vec4_Div(left, right);
}

// In place. An int vector cannot hold a float result: then NotImplemented, and Python falls back to
// the binary operator, binding the name to a new float vector (as int += float does).
static PyObject* pymathI32Vec4_IAdd(PyObject* left, PyObject* right) {
    int64_t a[4], b[4];
    int     done = Py_IS_TYPE(left, pymathI32Vec4_Type) && !pymathI32Vec4_Contagious(left, right) ? pymathI32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[4] = {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]};
    if (pymathI32Vec4_InRange(r[0]) < 0 || pymathI32Vec4_InRange(r[1]) < 0 || pymathI32Vec4_InRange(r[2]) < 0 || pymathI32Vec4_InRange(r[3]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec4*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    v[2] = (int32_t)r[2];
    v[3] = (int32_t)r[3];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec4_ISub(PyObject* left, PyObject* right) {
    int64_t a[4], b[4];
    int     done = Py_IS_TYPE(left, pymathI32Vec4_Type) && !pymathI32Vec4_Contagious(left, right) ? pymathI32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[4] = {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]};
    if (pymathI32Vec4_InRange(r[0]) < 0 || pymathI32Vec4_InRange(r[1]) < 0 || pymathI32Vec4_InRange(r[2]) < 0 || pymathI32Vec4_InRange(r[3]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec4*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    v[2] = (int32_t)r[2];
    v[3] = (int32_t)r[3];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec4_IMul(PyObject* left, PyObject* right) {
    int64_t a[4], b[4];
    int     done = Py_IS_TYPE(left, pymathI32Vec4_Type) && !pymathI32Vec4_Contagious(left, right) ? pymathI32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[4] = {a[0] * b[0], a[1] * b[1], a[2] * b[2], a[3] * b[3]};
    if (pymathI32Vec4_InRange(r[0]) < 0 || pymathI32Vec4_InRange(r[1]) < 0 || pymathI32Vec4_InRange(r[2]) < 0 || pymathI32Vec4_InRange(r[3]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec4*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    v[2] = (int32_t)r[2];
    v[3] = (int32_t)r[3];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec4_IFloorDiv(PyObject* left, PyObject* right) {
    int64_t a[4], b[4];
    int     done = Py_IS_TYPE(left, pymathI32Vec4_Type) && !pymathI32Vec4_Contagious(left, right) ? pymathI32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec4_NonZero(b) < 0)
        return NULL;
    int64_t r[4] = {pymathI32Vec4_FloorDivide(a[0], b[0]), pymathI32Vec4_FloorDivide(a[1], b[1]), pymathI32Vec4_FloorDivide(a[2], b[2]), pymathI32Vec4_FloorDivide(a[3], b[3])};
    if (pymathI32Vec4_InRange(r[0]) < 0 || pymathI32Vec4_InRange(r[1]) < 0 || pymathI32Vec4_InRange(r[2]) < 0 || pymathI32Vec4_InRange(r[3]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec4*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    v[2] = (int32_t)r[2];
    v[3] = (int32_t)r[3];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec4_IMod(PyObject* left, PyObject* right) {
    int64_t a[4], b[4];
    int     done = Py_IS_TYPE(left, pymathI32Vec4_Type) && !pymathI32Vec4_Contagious(left, right) ? pymathI32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec4_NonZero(b) < 0)
        return NULL;
    int64_t r[4] = {pymathI32Vec4_Modulo(a[0], b[0]), pymathI32Vec4_Modulo(a[1], b[1]), pymathI32Vec4_Modulo(a[2], b[2]), pymathI32Vec4_Modulo(a[3], b[3])};
    if (pymathI32Vec4_InRange(r[0]) < 0 || pymathI32Vec4_InRange(r[1]) < 0 || pymathI32Vec4_InRange(r[2]) < 0 || pymathI32Vec4_InRange(r[3]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec4*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    v[2] = (int32_t)r[2];
    v[3] = (int32_t)r[3];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec4_Neg(PyObject* self) {
    const int32_t* v = ((pymathI32Vec4*)self)->v;
    return pymathI32Vec4_Make(-(int64_t)v[0], -(int64_t)v[1], -(int64_t)v[2], -(int64_t)v[3]);
}

// +v: a copy.
static PyObject* pymathI32Vec4_Pos(PyObject* self) {
    const int32_t* v = ((pymathI32Vec4*)self)->v;
    return pymathI32Vec4_Make(v[0], v[1], v[2], v[3]);
}

static PyObject* pymathI32Vec4_Abs(PyObject* self) {
    const int32_t* v = ((pymathI32Vec4*)self)->v;
    return pymathI32Vec4_Make(v[0] < 0 ? -(int64_t)v[0] : v[0], v[1] < 0 ? -(int64_t)v[1] : v[1], v[2] < 0 ? -(int64_t)v[2] : v[2], v[3] < 0 ? -(int64_t)v[3] : v[3]);
}

static PyObject* pymathI32Vec4_Copy(PyObject* self, PyObject* unused) {
    return pymathI32Vec4_Pos(self);
}

static PyObject* pymathI32Vec4_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathI32Vec4_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathI32Vec4_Type) < 0)
        return NULL;
    const int32_t* a = ((pymathI32Vec4*)args[0])->v;
    const int32_t* b = ((pymathI32Vec4*)args[1])->v;
    return PyLong_FromLongLong((int64_t)a[0] * b[0] + (int64_t)a[1] * b[1] + (int64_t)a[2] * b[2] + (int64_t)a[3] * b[3]);
}

static PyMemberDef pymathI32Vec4_Members[] = {
    {"x", Py_T_INT, offsetof(pymathI32Vec4, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathI32Vec4, v[1]), 0, NULL},
    {"z", Py_T_INT, offsetof(pymathI32Vec4, v[2]), 0, NULL},
    {"w", Py_T_INT, offsetof(pymathI32Vec4, v[3]), 0, NULL},
    {NULL},
};

// (type, (x, y, ...)): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathI32Vec4_Reduce(PyObject* self, PyObject* unused) {
    const int32_t* v = ((pymathI32Vec4*)self)->v;
    return Py_BuildValue("O(iiii)", (PyObject*)Py_TYPE(self), (int)v[0], (int)v[1], (int)v[2], (int)v[3]);
}

static PyMethodDef pymathI32Vec4_Methods[] = {
    {"__reduce__", pymathI32Vec4_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy", pymathI32Vec4_Copy, METH_NOARGS, "copy()"},
    {"dot", (PyCFunction)(void (*)(void))pymathI32Vec4_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b) -> int"},
    {NULL},
};

static PyType_Slot pymathI32Vec4_Slots[] = {
    {Py_tp_new,                  pymathI32Vec4_New},
    {Py_tp_repr,                 pymathI32Vec4_Repr},
    {Py_tp_dealloc,              pymathI32Vec4_Free},
    {Py_tp_richcompare,          pymathI32Vec4_Compare},
    {Py_tp_members,              pymathI32Vec4_Members},
    {Py_tp_methods,              pymathI32Vec4_Methods},
    {Py_sq_length,               pymathI32Vec4_Length},
    {Py_sq_item,                 pymathI32Vec4_Item},
    {Py_sq_ass_item,             pymathI32Vec4_AssignItem},
    {Py_bf_getbuffer,            pymathI32Vec4_GetBuffer},
    {Py_bf_releasebuffer,        pymathI32Vec4_ReleaseBuffer},
    {Py_nb_add,                  pymathI32Vec4_Add},
    {Py_nb_subtract,             pymathI32Vec4_Sub},
    {Py_nb_multiply,             pymathI32Vec4_Mul},
    {Py_nb_true_divide,          pymathI32Vec4_Div},
    {Py_nb_floor_divide,         pymathI32Vec4_FloorDiv},
    {Py_nb_remainder,            pymathI32Vec4_Mod},
    {Py_nb_inplace_add,          pymathI32Vec4_IAdd},
    {Py_nb_inplace_subtract,     pymathI32Vec4_ISub},
    {Py_nb_inplace_multiply,     pymathI32Vec4_IMul},
    {Py_nb_inplace_floor_divide, pymathI32Vec4_IFloorDiv},
    {Py_nb_inplace_remainder,    pymathI32Vec4_IMod},
    {Py_nb_negative,             pymathI32Vec4_Neg},
    {Py_nb_positive,             pymathI32Vec4_Pos},
    {Py_nb_absolute,             pymathI32Vec4_Abs},
    {Py_tp_doc,                  "i32vec4(x=0, y=0, z=0, w=0)"},
    {0, NULL},
};

static PyType_Spec pymathI32Vec4_Spec = {
    .name      = "jora.math.i32vec4",
    .basicsize = sizeof(pymathI32Vec4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathI32Vec4_Slots,
};

int pymathI32Vec4_Define(PyObject* module) {
    if (!pymathI32Vec4_Type)
        pymathI32Vec4_Type = (PyTypeObject*)PyType_FromSpec(&pymathI32Vec4_Spec);
    if (!pymathI32Vec4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32vec4", (PyObject*)pymathI32Vec4_Type);
}
