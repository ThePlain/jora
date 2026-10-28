#ifndef JORA_PYMATH_INTS_H
#define JORA_PYMATH_INTS_H

#include <floats.h>

// The int32 twins of the float types: `n` packed int32 after the object header, format 'i' through
// the buffer protocol. Results that leave the int32 range raise OverflowError; //, % follow Python's
// floor rules. Contagion as in Python: a float or the float twin on either side, or true division,
// gives the float twin (i32vec2 / 2 -> f32vec2). Each type names its float twin as Name##_Twin.

int32_t*  pymath_Ints(PyObject* self);
PyObject* pymath_MakeInts(PyTypeObject* type, int n, const int64_t* values);
PyObject* pymath_IntsRepr(PyObject* self, int n);
PyObject* pymath_IntsItem(PyObject* self, Py_ssize_t index, int n);
int       pymath_IntsAssignItem(PyObject* self, Py_ssize_t index, PyObject* value, int n);
int       pymath_IntsGetBuffer(PyObject* self, Py_buffer* view, int flags, int n);
PyObject* pymath_IntsCompare(PyObject* self, PyObject* other, int op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_IntsBinary(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_IntsInPlace(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_IntsUnary(PyObject* self, char op, int n);
PyObject* pymath_IntsDot(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n);
int       pymath_IntsAssign(PyObject* value, PyTypeObject* type, int n, int32_t* out);

// The per-type glue of a type of N int32: length, items, buffer, equality, copy.
#define PYMATH_INTS(Name, N)                                                          \
    static Py_ssize_t Name##_Length(PyObject* self) {                                 \
        return N;                                                                     \
    }                                                                                 \
    static PyObject* Name##_Item(PyObject* self, Py_ssize_t index) {                  \
        return pymath_IntsItem(self, index, N);                                       \
    }                                                                                 \
    static int Name##_AssItem(PyObject* self, Py_ssize_t index, PyObject* value) {    \
        return pymath_IntsAssignItem(self, index, value, N);                          \
    }                                                                                 \
    static int Name##_GetBuffer(PyObject* self, Py_buffer* view, int flags) {         \
        return pymath_IntsGetBuffer(self, view, flags, N);                            \
    }                                                                                 \
    static void Name##_ReleaseBuffer(PyObject* self, Py_buffer* view) {               \
    }                                                                                 \
    static PyObject* Name##_Compare(PyObject* self, PyObject* other, int op) {        \
        return pymath_IntsCompare(self, other, op, Name##_Type, Name##_Twin, N);      \
    }                                                                                 \
    static PyObject* Name##_Repr(PyObject* self) {                                    \
        return pymath_IntsRepr(self, N);                                              \
    }                                                                                 \
    static PyObject* Name##_Copy(PyObject* self, PyObject* unused) {                  \
        int64_t values[N];                                                            \
        for (int i = 0; i < N; ++i)                                                   \
            values[i] = pymath_Ints(self)[i];                                         \
        return pymath_MakeInts(Py_TYPE(self), N, values);                             \
    }                                                                                 \
    static PyObject* Name##_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) { \
        return pymath_IntsNew(type, args, kwgs, Name##_Keywords, N);                  \
    }

#define PYMATH_INTS_SLOTS(Name)              \
    {Py_tp_new,           Name##_New},       \
    {Py_tp_repr,          Name##_Repr},      \
    {Py_tp_dealloc,       pymath_Free},      \
    {Py_tp_richcompare,   Name##_Compare},   \
    {Py_sq_length,        Name##_Length},    \
    {Py_sq_item,          Name##_Item},      \
    {Py_sq_ass_item,      Name##_AssItem},   \
    {Py_bf_getbuffer,     Name##_GetBuffer}, \
    {Py_bf_releasebuffer, Name##_ReleaseBuffer}

#define PYMATH_INTS_ARITHMETIC(Name, N)                                                      \
    static PyObject* Name##_Add(PyObject* left, PyObject* right) {                           \
        return pymath_IntsBinary(left, right, '+', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_Sub(PyObject* left, PyObject* right) {                           \
        return pymath_IntsBinary(left, right, '-', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_Mul(PyObject* left, PyObject* right) {                           \
        return pymath_IntsBinary(left, right, '*', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_FloorDiv(PyObject* left, PyObject* right) {                      \
        return pymath_IntsBinary(left, right, 'f', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_TrueDiv(PyObject* left, PyObject* right) {                       \
        return pymath_IntsBinary(left, right, '/', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_Mod(PyObject* left, PyObject* right) {                           \
        return pymath_IntsBinary(left, right, '%', Name##_Type, Name##_Twin, N);             \
    }                                                                                        \
    static PyObject* Name##_IAdd(PyObject* left, PyObject* right) {                          \
        return pymath_IntsInPlace(left, right, '+', Name##_Type, Name##_Twin, N);            \
    }                                                                                        \
    static PyObject* Name##_ISub(PyObject* left, PyObject* right) {                          \
        return pymath_IntsInPlace(left, right, '-', Name##_Type, Name##_Twin, N);            \
    }                                                                                        \
    static PyObject* Name##_IMul(PyObject* left, PyObject* right) {                          \
        return pymath_IntsInPlace(left, right, '*', Name##_Type, Name##_Twin, N);            \
    }                                                                                        \
    static PyObject* Name##_IFloorDiv(PyObject* left, PyObject* right) {                     \
        return pymath_IntsInPlace(left, right, 'f', Name##_Type, Name##_Twin, N);            \
    }                                                                                        \
    static PyObject* Name##_IMod(PyObject* left, PyObject* right) {                          \
        return pymath_IntsInPlace(left, right, '%', Name##_Type, Name##_Twin, N);            \
    }                                                                                        \
    static PyObject* Name##_Neg(PyObject* self) {                                            \
        return pymath_IntsUnary(self, '-', N);                                               \
    }                                                                                        \
    static PyObject* Name##_Pos(PyObject* self) {                                            \
        return pymath_IntsUnary(self, '+', N);                                               \
    }                                                                                        \
    static PyObject* Name##_Abs(PyObject* self) {                                            \
        return pymath_IntsUnary(self, 'a', N);                                               \
    }                                                                                        \
    static PyObject* Name##_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) { \
        return pymath_IntsDot(args, nargs, Name##_Type, N);                                  \
    }

#define PYMATH_INTS_ARITHMETIC_SLOTS(Name)          \
    {Py_nb_add,                  Name##_Add},       \
    {Py_nb_subtract,             Name##_Sub},       \
    {Py_nb_multiply,             Name##_Mul},       \
    {Py_nb_true_divide, Name##_TrueDiv},            \
    {Py_nb_floor_divide,         Name##_FloorDiv},  \
    {Py_nb_remainder,            Name##_Mod},       \
    {Py_nb_inplace_add,          Name##_IAdd},      \
    {Py_nb_inplace_subtract,     Name##_ISub},      \
    {Py_nb_inplace_multiply,     Name##_IMul},      \
    {Py_nb_inplace_floor_divide, Name##_IFloorDiv}, \
    {Py_nb_inplace_remainder,    Name##_IMod},      \
    {Py_nb_negative,             Name##_Neg},       \
    {Py_nb_positive,             Name##_Pos},       \
    {Py_nb_absolute,             Name##_Abs}

PyObject* pymath_IntsNew(PyTypeObject* type, PyObject* args, PyObject* kwgs, const char* const* keywords, int n);

#endif
