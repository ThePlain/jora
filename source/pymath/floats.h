#ifndef JORA_PYMATH_FLOATS_H
#define JORA_PYMATH_FLOATS_H

#include <args.h>

// The types are final (no Py_TPFLAGS_BASETYPE) and keep the default tp_alloc/tp_free: type checks
// are exact (Py_IS_TYPE) and values are made with PyType_GenericAlloc, freed with PyObject_Free.
//
// Every math type is `n` packed float32 right after the object header (pymathFloats only names
// where they start; mutable values compare equal by value and have no hash): the buffer protocol gives them as
// format 'f', shape (n,), so numpy.asarray() needs no __array__ and a jora.gl record field of the
// same size takes the value as is.
typedef struct {
    PyObject_HEAD

    float v[1];
} pymathFloats;

#define PYMATH_PI 3.14159265358979323846

float*    pymath_Values(PyObject* self);
PyObject* pymath_Make(PyTypeObject* type, int n, const double* values);
void      pymath_Free(PyObject* self);
PyObject* pymath_Repr(PyObject* self, int n, int precision);
PyObject* pymath_Item(PyObject* self, Py_ssize_t index, int n);
int       pymath_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value, int n);
int       pymath_GetBuffer(PyObject* self, Py_buffer* view, int flags, int n);
PyObject* pymath_Compare(PyObject* self, PyObject* other, int op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_Binary(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_InPlace(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n);
PyObject* pymath_Unary(PyObject* self, char op, int n);
double    pymath_Length(PyObject* self, int n);
PyObject* pymath_Normalized(PyObject* self, int n);
PyObject* pymath_Dot(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n);
PyObject* pymath_Lerp(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n);
PyObject* pymath_Extreme(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n, int high);
PyObject* pymath_Clamp(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n);
int       pymath_Assign(PyObject* value, PyTypeObject* type, int n, float* out);

// Each type names its int twin as Name##_Twin (NULL when it has none): mixed operations and
// comparisons read the twin's ints, results stay float.
//
// The per-type glue of a type of N floats: length, items, buffer, equality, copy.
#define PYMATH_FLOATS(Name, N)                                                     \
    static Py_ssize_t Name##_Length(PyObject* self) {                              \
        return N;                                                                  \
    }                                                                              \
    static int Name##_AssItem(PyObject* self, Py_ssize_t index, PyObject* value) { \
        return pymath_AssignItem(self, index, value, N);                           \
    }                                                                              \
    static PyObject* Name##_Item(PyObject* self, Py_ssize_t index) {               \
        return pymath_Item(self, index, N);                                        \
    }                                                                              \
    static int Name##_GetBuffer(PyObject* self, Py_buffer* view, int flags) {      \
        return pymath_GetBuffer(self, view, flags, N);                             \
    }                                                                              \
    static void Name##_ReleaseBuffer(PyObject* self, Py_buffer* view) {            \
    }                                                                              \
    static PyObject* Name##_Compare(PyObject* self, PyObject* other, int op) {     \
        return pymath_Compare(self, other, op, Name##_Type, Name##_Twin, N);       \
    }                                                                              \
    static PyObject* Name##_Copy(PyObject* self, PyObject* unused) {               \
        double values[N];                                                          \
        for (int i = 0; i < N; ++i)                                                \
            values[i] = pymath_Values(self)[i];                                    \
        return pymath_Make(Py_TYPE(self), N, values);                              \
    }

#define PYMATH_FLOATS_SLOTS(Name)            \
    {Py_tp_dealloc,       pymath_Free},      \
    {Py_tp_richcompare,   Name##_Compare},   \
    {Py_sq_length,        Name##_Length},    \
    {Py_sq_item,          Name##_Item},      \
    {Py_sq_ass_item,      Name##_AssItem},   \
    {Py_bf_getbuffer,     Name##_GetBuffer}, \
    {Py_bf_releasebuffer, Name##_ReleaseBuffer}

#define PYMATH_FLOATS_ARITHMETIC(Name, N)                                                     \
    static PyObject* Name##_Add(PyObject* left, PyObject* right) {                            \
        return pymath_Binary(left, right, '+', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_Sub(PyObject* left, PyObject* right) {                            \
        return pymath_Binary(left, right, '-', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_Mul(PyObject* left, PyObject* right) {                            \
        return pymath_Binary(left, right, '*', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_Div(PyObject* left, PyObject* right) {                            \
        return pymath_Binary(left, right, '/', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_IAdd(PyObject* left, PyObject* right) {                           \
        return pymath_InPlace(left, right, '+', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_ISub(PyObject* left, PyObject* right) {                           \
        return pymath_InPlace(left, right, '-', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_IMul(PyObject* left, PyObject* right) {                           \
        return pymath_InPlace(left, right, '*', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_IDiv(PyObject* left, PyObject* right) {                           \
        return pymath_InPlace(left, right, '/', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_FloorDiv(PyObject* left, PyObject* right) {                       \
        return pymath_Binary(left, right, 'f', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_Mod(PyObject* left, PyObject* right) {                            \
        return pymath_Binary(left, right, '%', Name##_Type, Name##_Twin, N);                  \
    }                                                                                         \
    static PyObject* Name##_IFloorDiv(PyObject* left, PyObject* right) {                      \
        return pymath_InPlace(left, right, 'f', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_IMod(PyObject* left, PyObject* right) {                           \
        return pymath_InPlace(left, right, '%', Name##_Type, Name##_Twin, N);                 \
    }                                                                                         \
    static PyObject* Name##_Neg(PyObject* self) {                                             \
        return pymath_Unary(self, '-', N);                                                    \
    }                                                                                         \
    static PyObject* Name##_Pos(PyObject* self) {                                             \
        return pymath_Unary(self, '+', N);                                                    \
    }                                                                                         \
    static PyObject* Name##_Abs(PyObject* self) {                                             \
        return pymath_Unary(self, 'a', N);                                                    \
    }                                                                                         \
    static PyObject* Name##_GetLength(PyObject* self, void* closure) {                        \
        return PyFloat_FromDouble(pymath_Length(self, N));                                    \
    }                                                                                         \
    static PyObject* Name##_Normalized(PyObject* self, PyObject* unused) {                    \
        return pymath_Normalized(self, N);                                                    \
    }                                                                                         \
    static PyObject* Name##_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {  \
        return pymath_Dot(args, nargs, Name##_Type, N);                                       \
    }                                                                                         \
    static PyObject* Name##_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) { \
        return pymath_Lerp(args, nargs, Name##_Type, N);                                      \
    }                                                                                         \
    static PyObject* Name##_Min(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {  \
        return pymath_Extreme(args, nargs, Name##_Type, N, 0);                                \
    }                                                                                         \
    static PyObject* Name##_Max(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {  \
        return pymath_Extreme(args, nargs, Name##_Type, N, 1);                                \
    }                                                                                         \
    static PyObject* Name##_Clamp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) { \
        return pymath_Clamp(args, nargs, Name##_Type, N);                                     \
    }

// The component-wise static methods every float vector has, for its method table.
#define PYMATH_FLOATS_EXTREMES(Name)                                                                            \
    {"min", (PyCFunction)(void (*)(void))Name##_Min, METH_FASTCALL | METH_STATIC, "min(a, b): component-wise"}, \
    {"max", (PyCFunction)(void (*)(void))Name##_Max, METH_FASTCALL | METH_STATIC, "max(a, b): component-wise"}, \
    {"clamp", (PyCFunction)(void (*)(void))Name##_Clamp, METH_FASTCALL | METH_STATIC,                          \
     "clamp(v, lo, hi): component-wise"}

#define PYMATH_FLOATS_ARITHMETIC_SLOTS(Name)        \
    {Py_nb_add, Name##_Add},                        \
    {Py_nb_subtract, Name##_Sub},                   \
    {Py_nb_multiply, Name##_Mul},                   \
    {Py_nb_true_divide, Name##_Div},                \
    {Py_nb_inplace_add, Name##_IAdd},               \
    {Py_nb_inplace_subtract, Name##_ISub},          \
    {Py_nb_inplace_multiply, Name##_IMul},          \
    {Py_nb_inplace_true_divide, Name##_IDiv},       \
    {Py_nb_floor_divide, Name##_FloorDiv},          \
    {Py_nb_remainder, Name##_Mod},                  \
    {Py_nb_inplace_floor_divide, Name##_IFloorDiv}, \
    {Py_nb_inplace_remainder, Name##_IMod},         \
    {Py_nb_negative, Name##_Neg},                   \
    {Py_nb_positive, Name##_Pos},                   \
    {Py_nb_absolute, Name##_Abs}

#endif
