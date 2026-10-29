#include <f32mat4.h>
#include <f32quat.h>
#include <f32vec3.h>
#include <f32vec4.h>
#include <args.h>

PyTypeObject* pymathF32Mat4_Type = NULL;

#define M(m, i, j) (m)[(i) * 4 + (j)]

PyObject* pymathF32Mat4_Make(const double* m) {
    pymathF32Mat4* self = (pymathF32Mat4*)PyType_GenericAlloc(pymathF32Mat4_Type, 0);
    if (!self)
        return NULL;
    for (int i = 0; i < 16; ++i)
        self->v[i] = (float)m[i];
    return (PyObject*)self;
}

static void pymathF32Mat4_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

static Py_ssize_t pymathF32Mat4_Length(PyObject* self) {
    return 16;
}

static PyObject* pymathF32Mat4_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 16) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF32Mat4*)self)->v[index]);
}

static int pymathF32Mat4_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 16) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    ((pymathF32Mat4*)self)->v[index] = (float)number;
    return 0;
}

static const Py_ssize_t pymathF32Mat4_Shape[1] = {16};
static const Py_ssize_t pymathF32Mat4_Stride   = sizeof(float);

static int pymathF32Mat4_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF32Mat4*)self)->v;
    view->len        = sizeof(((pymathF32Mat4*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(float);
    view->format     = (flags & PyBUF_FORMAT) ? "f" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF32Mat4_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF32Mat4_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF32Mat4_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyObject* pymathF32Mat4_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathF32Mat4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* a    = ((pymathF32Mat4*)self)->v;
    const float* b    = ((pymathF32Mat4*)other)->v;
    bool         same = true;
    for (int i = 0; i < 16; ++i)
        same = same && a[i] == b[i];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

static PyObject* pymathF32Mat4_Copy(PyObject* self, PyObject* unused) {
    pymathF32Mat4* copy = (pymathF32Mat4*)PyType_GenericAlloc(pymathF32Mat4_Type, 0);
    if (!copy)
        return NULL;
    memcpy(copy->v, ((pymathF32Mat4*)self)->v, sizeof(copy->v));
    return (PyObject*)copy;
}

static PyObject* pymathF32Mat4_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"m11", "m12", "m13", "m14", "m21", "m22", "m23", "m24",
                               "m31", "m32", "m33", "m34", "m41", "m42", "m43", "m44", NULL};
    double m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddddddddddddddd:f32mat4", keywords,
                                     &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7],
                                     &m[8], &m[9], &m[10], &m[11], &m[12], &m[13], &m[14], &m[15]))
        return NULL;
    return pymathF32Mat4_Make(m);
}

static PyObject* pymathF32Mat4_Repr(PyObject* self) {
    const float* m = ((pymathF32Mat4*)self)->v;
    char         text[16 * 32];
    int          length = 0;
    for (int i = 0; i < 4; ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, "    %.4f, %.4f, %.4f, %.4f,\n",
                           (double)M(m, i, 0), (double)M(m, i, 1), (double)M(m, i, 2), (double)M(m, i, 3));
    return PyUnicode_FromFormat("f32mat4(\n%s)", text);
}

// Maps x in [x, x + w] to [-1, 1], y in [y, y + h] to [1, -1] (y down on screen), z in [near, far]
// to [-1, 1].
static PyObject* pymathF32Mat4_Orthographic(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double x, y, w, h, near, far;
    if (jora_Positional("orthographic", nargs, 6, 6) < 0 || jora_Double(args[0], &x) < 0 || jora_Double(args[1], &y) < 0 ||
        jora_Double(args[2], &w) < 0 || jora_Double(args[3], &h) < 0 || jora_Double(args[4], &near) < 0 ||
        jora_Double(args[5], &far) < 0)
        return NULL;
    if (w == 0.0 || h == 0.0 || far == near) {
        PyErr_SetString(PyExc_ValueError, "orthographic box has no extent");
        return NULL;
    }
    double l = x, r = x + w, b = y + h, t = y;
    double m[16] = {
        2.0 / (r - l),      0.0,                0.0,                          0.0,
        0.0,                2.0 / (t - b),      0.0,                          0.0,
        0.0,                0.0,                2.0 / (far - near),           0.0,
        -(r + l) / (r - l), -(t + b) / (t - b), -(far + near) / (far - near), 1.0,
    };
    return pymathF32Mat4_Make(m);
}

// fov in degrees, vertical. Left-handed, w = z: z in [near, far] to [0, 1] after the divide.
static PyObject* pymathF32Mat4_Perspective(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double fov, aspect, near, far;
    if (jora_Positional("perspective", nargs, 4, 4) < 0 || jora_Double(args[0], &fov) < 0 ||
        jora_Double(args[1], &aspect) < 0 || jora_Double(args[2], &near) < 0 || jora_Double(args[3], &far) < 0)
        return NULL;
    double half = fov * PYMATH_PI / 360.0;
    if (aspect == 0.0 || far == near || tan(half) == 0.0) {
        PyErr_SetString(PyExc_ValueError, "perspective has no extent");
        return NULL;
    }
    double y = 1.0 / tan(half);
    double m[16] = {
        y / aspect, 0.0, 0.0,                       0.0,
        0.0,        y,   0.0,                       0.0,
        0.0,        0.0, far / (far - near),        1.0,
        0.0,        0.0, -near * far / (far - near), 0.0,
    };
    return pymathF32Mat4_Make(m);
}

static PyObject* pymathF32Mat4_ScaleRotateTranslate(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    const char* name = "scale_rotate_translate";
    if (jora_Positional(name, nargs, 3, 3) < 0 || jora_Instance(name, 1, args[0], pymathF32Vec3_Type) < 0 ||
        jora_Instance(name, 2, args[1], pymathF32Quat_Type) < 0 || jora_Instance(name, 3, args[2], pymathF32Vec3_Type) < 0)
        return NULL;
    PyObject* scale     = args[0];
    PyObject* rotation  = args[1];
    PyObject* translate = args[2];
    const float* q = ((pymathF32Quat*)rotation)->v;
    const float* s = ((pymathF32Vec3*)scale)->v;
    const float* t = ((pymathF32Vec3*)translate)->v;
    double qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    double sx = s[0], sy = s[1], sz = s[2];
    double xx = 2 * qx * qx, yy = 2 * qy * qy, zz = 2 * qz * qz;
    double xy = 2 * qx * qy, xz = 2 * qx * qz, yz = 2 * qy * qz;
    double wx = 2 * qw * qx, wy = 2 * qw * qy, wz = 2 * qw * qz;
    double m[16] = {
        sx * (1 - yy - zz), sx * (xy + wz),     sx * (xz - wy),     0.0,
        sy * (xy - wz),     sy * (1 - xx - zz), sy * (yz + wx),     0.0,
        sz * (xz + wy),     sz * (yz - wx),     sz * (1 - xx - yy), 0.0,
        t[0],               t[1],               t[2],               1.0,
    };
    return pymathF32Mat4_Make(m);
}

// The cofactors of `a` (transposed: the adjugate) into c; returns the determinant.
static double pymathF32Mat4_Adjugate(const double* a, double* c) {
    c[0]  =  a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    c[4]  = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    c[8]  =  a[4] * a[9]  * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    c[12] = -a[4] * a[9]  * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    c[1]  = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    c[5]  =  a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    c[9]  = -a[0] * a[9]  * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    c[13] =  a[0] * a[9]  * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    c[2]  =  a[1] * a[6]  * a[15] - a[1] * a[7]  * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7]  - a[13] * a[3] * a[6];
    c[6]  = -a[0] * a[6]  * a[15] + a[0] * a[7]  * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7]  + a[12] * a[3] * a[6];
    c[10] =  a[0] * a[5]  * a[15] - a[0] * a[7]  * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7]  - a[12] * a[3] * a[5];
    c[14] = -a[0] * a[5]  * a[14] + a[0] * a[6]  * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6]  + a[12] * a[2] * a[5];
    c[3]  = -a[1] * a[6]  * a[11] + a[1] * a[7]  * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9]  * a[2] * a[7]  + a[9]  * a[3] * a[6];
    c[7]  =  a[0] * a[6]  * a[11] - a[0] * a[7]  * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8]  * a[2] * a[7]  - a[8]  * a[3] * a[6];
    c[11] = -a[0] * a[5]  * a[11] + a[0] * a[7]  * a[9]  + a[4] * a[1] * a[11] - a[4] * a[3] * a[9]  - a[8]  * a[1] * a[7]  + a[8]  * a[3] * a[5];
    c[15] =  a[0] * a[5]  * a[10] - a[0] * a[6]  * a[9]  - a[4] * a[1] * a[10] + a[4] * a[2] * a[9]  + a[8]  * a[1] * a[6]  - a[8]  * a[2] * a[5];
    return a[0] * c[0] + a[1] * c[4] + a[2] * c[8] + a[3] * c[12];
}

// The full inverse (cofactors in double); a singular matrix has none.
static PyObject* pymathF32Mat4_Invert(PyObject* self) {
    const float* m = ((pymathF32Mat4*)self)->v;
    double       a[16], c[16];
    for (int i = 0; i < 16; ++i)
        a[i] = m[i];
    double det = pymathF32Mat4_Adjugate(a, c);
    if (det == 0.0 || !isfinite(det)) {
        PyErr_SetString(PyExc_ValueError, "matrix is singular");
        return NULL;
    }
    for (int i = 0; i < 16; ++i)
        c[i] /= det;
    return pymathF32Mat4_Make(c);
}

// The inverse of an affine matrix whose axis rows are mutually orthogonal (a rotation times any
// scale, no shear), unchecked: the caller knows. Row i of length s becomes column i over s^2, the
// translation is moved back through the new rows.
static PyObject* pymathF32Mat4_OrthogonalInverse(PyObject* self, PyObject* unused) {
    const float* m = ((pymathF32Mat4*)self)->v;
    double       out[16] = {0};
    for (int i = 0; i < 3; ++i) {
        double length = (double)M(m, i, 0) * M(m, i, 0) + (double)M(m, i, 1) * M(m, i, 1) + (double)M(m, i, 2) * M(m, i, 2);
        if (length == 0.0) {
            PyErr_SetString(PyExc_ValueError, "matrix is singular");
            return NULL;
        }
        for (int j = 0; j < 3; ++j)
            M(out, j, i) = M(m, i, j) / length;
    }
    for (int c = 0; c < 3; ++c)
        M(out, 3, c) = -((double)M(m, 3, 0) * M(out, 0, c) + (double)M(m, 3, 1) * M(out, 1, c) + (double)M(m, 3, 2) * M(out, 2, c));
    M(out, 3, 3) = 1.0;
    return pymathF32Mat4_Make(out);
}

// Laplace over the 2x2 minors of the first two rows and of the last two: 12 minors, not 16 cofactors.
static PyObject* pymathF32Mat4_GetDet(PyObject* self, void* closure) {
    const float* m = ((pymathF32Mat4*)self)->v;
    double       a[16];                                     // the minors in double: float32 loses the small determinants
    for (int i = 0; i < 16; ++i)
        a[i] = m[i];
    double s0 = a[0] * a[5] - a[4] * a[1], s1 = a[0] * a[6] - a[4] * a[2], s2 = a[0] * a[7] - a[4] * a[3];
    double s3 = a[1] * a[6] - a[5] * a[2], s4 = a[1] * a[7] - a[5] * a[3], s5 = a[2] * a[7] - a[6] * a[3];
    double c0 = a[8] * a[13] - a[12] * a[9], c1 = a[8] * a[14] - a[12] * a[10], c2 = a[8] * a[15] - a[12] * a[11];
    double c3 = a[9] * a[14] - a[13] * a[10], c4 = a[9] * a[15] - a[13] * a[11], c5 = a[10] * a[15] - a[14] * a[11];
    return PyFloat_FromDouble(s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0);
}

static PyObject* pymathF32Mat4_Transposed(PyObject* self, PyObject* unused) {
    const float* m = ((pymathF32Mat4*)self)->v;
    double       out[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            M(out, i, j) = M(m, j, i);
    return pymathF32Mat4_Make(out);
}

// a @ b: row k of the result is row k of b carried through a.
static void pymathF32Mat4_Product(const float* a, const float* b, double* out) {
    for (int k = 0; k < 4; ++k)
        for (int c = 0; c < 4; ++c)
            out[k * 4 + c] = (double)M(b, k, 0) * M(a, 0, c) + (double)M(b, k, 1) * M(a, 1, c) +
                             (double)M(b, k, 2) * M(a, 2, c) + (double)M(b, k, 3) * M(a, 3, c);
}

// a @ b applies b, then a: (a @ b) @ v == a @ (b @ v). A vec3 is a point (w = 1, no divide),
// a vec4 is taken whole.
static PyObject* pymathF32Mat4_MatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathF32Mat4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* m = ((pymathF32Mat4*)left)->v;
    if (Py_IS_TYPE(right, pymathF32Vec3_Type)) {
        const float* v = ((pymathF32Vec3*)right)->v;
        double x = v[0], y = v[1], z = v[2];
        return pymathF32Vec3_Make(x * M(m, 0, 0) + y * M(m, 1, 0) + z * M(m, 2, 0) + M(m, 3, 0),
                                  x * M(m, 0, 1) + y * M(m, 1, 1) + z * M(m, 2, 1) + M(m, 3, 1),
                                  x * M(m, 0, 2) + y * M(m, 1, 2) + z * M(m, 2, 2) + M(m, 3, 2));
    }
    if (Py_IS_TYPE(right, pymathF32Vec4_Type)) {
        const float* v = ((pymathF32Vec4*)right)->v;
        double x = v[0], y = v[1], z = v[2], w = v[3];
        return pymathF32Vec4_Make(x * M(m, 0, 0) + y * M(m, 1, 0) + z * M(m, 2, 0) + w * M(m, 3, 0),
                                  x * M(m, 0, 1) + y * M(m, 1, 1) + z * M(m, 2, 1) + w * M(m, 3, 1),
                                  x * M(m, 0, 2) + y * M(m, 1, 2) + z * M(m, 2, 2) + w * M(m, 3, 2),
                                  x * M(m, 0, 3) + y * M(m, 1, 3) + z * M(m, 2, 3) + w * M(m, 3, 3));
    }
    if (Py_IS_TYPE(right, pymathF32Mat4_Type)) {
        double out[16];
        pymathF32Mat4_Product(m, ((pymathF32Mat4*)right)->v, out);
        return pymathF32Mat4_Make(out);
    }
    Py_RETURN_NOTIMPLEMENTED;
}

// a @= b: a becomes a @ b in place (b a matrix).
static PyObject* pymathF32Mat4_IMatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathF32Mat4_Type) || !Py_IS_TYPE(right, pymathF32Mat4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    float* m = ((pymathF32Mat4*)left)->v;
    double out[16];
    pymathF32Mat4_Product(m, ((pymathF32Mat4*)right)->v, out);
    for (int i = 0; i < 16; ++i)
        m[i] = (float)out[i];
    return Py_NewRef(left);
}

// c1..c4: the stored rows (m11..m14, ...), r1..r4: the stored columns (m11, m21, m31, m41, ...).
static PyObject* pymathF32Mat4_GetLine(PyObject* self, void* closure) {
    const float* m     = ((pymathF32Mat4*)self)->v;
    int          which = (int)(intptr_t)closure;
    int          i     = which & 3;
    if (which < 4)
        return pymathF32Vec4_Make(M(m, i, 0), M(m, i, 1), M(m, i, 2), M(m, i, 3));
    return pymathF32Vec4_Make(M(m, 0, i), M(m, 1, i), M(m, 2, i), M(m, 3, i));
}

#define PYMATH_M(i, j) {"m" #i #j, Py_T_FLOAT, offsetof(pymathF32Mat4, v[((i) - 1) * 4 + (j) - 1]), 0, NULL}

static PyMemberDef pymathF32Mat4_Members[] = {
    PYMATH_M(1, 1), PYMATH_M(1, 2), PYMATH_M(1, 3), PYMATH_M(1, 4),
    PYMATH_M(2, 1), PYMATH_M(2, 2), PYMATH_M(2, 3), PYMATH_M(2, 4),
    PYMATH_M(3, 1), PYMATH_M(3, 2), PYMATH_M(3, 3), PYMATH_M(3, 4),
    PYMATH_M(4, 1), PYMATH_M(4, 2), PYMATH_M(4, 3), PYMATH_M(4, 4),
    {NULL},
};

static PyGetSetDef pymathF32Mat4_GetSet[] = {
    {"det", pymathF32Mat4_GetDet, NULL, "the determinant", NULL},
    {"c1", pymathF32Mat4_GetLine, NULL, "(m11, m12, m13, m14)", (void*)0},
    {"c2", pymathF32Mat4_GetLine, NULL, "(m21, m22, m23, m24)", (void*)1},
    {"c3", pymathF32Mat4_GetLine, NULL, "(m31, m32, m33, m34)", (void*)2},
    {"c4", pymathF32Mat4_GetLine, NULL, "(m41, m42, m43, m44)", (void*)3},
    {"r1", pymathF32Mat4_GetLine, NULL, "(m11, m21, m31, m41)", (void*)4},
    {"r2", pymathF32Mat4_GetLine, NULL, "(m12, m22, m32, m42)", (void*)5},
    {"r3", pymathF32Mat4_GetLine, NULL, "(m13, m23, m33, m43)", (void*)6},
    {"r4", pymathF32Mat4_GetLine, NULL, "(m14, m24, m34, m44)", (void*)7},
    {NULL},
};

// (type, components): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF32Mat4_Reduce(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Mat4*)self)->v;
    return Py_BuildValue("O(dddddddddddddddd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1], (double)v[2], (double)v[3], (double)v[4], (double)v[5], (double)v[6], (double)v[7], (double)v[8], (double)v[9], (double)v[10], (double)v[11], (double)v[12], (double)v[13], (double)v[14], (double)v[15]);
}

static PyMethodDef pymathF32Mat4_Methods[] = {
    {"__reduce__", pymathF32Mat4_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy",                   pymathF32Mat4_Copy,                  METH_NOARGS,               "copy()"},
    {"transposed",             pymathF32Mat4_Transposed,            METH_NOARGS,               "transposed()"},
    {"orthogonal_inverse",     pymathF32Mat4_OrthogonalInverse,     METH_NOARGS,
        "orthogonal_inverse(): the inverse of rotation x scale x translation, no shear; unchecked"},
    {"orthographic",           (PyCFunction)(void (*)(void))pymathF32Mat4_Orthographic,          METH_FASTCALL | METH_CLASS, "orthographic(x, y, w, h, near, far)"},
    {"perspective",            (PyCFunction)(void (*)(void))pymathF32Mat4_Perspective,           METH_FASTCALL | METH_CLASS, "perspective(fov, aspect, near, far): fov in degrees"},
    {"scale_rotate_translate", (PyCFunction)(void (*)(void))pymathF32Mat4_ScaleRotateTranslate, METH_FASTCALL | METH_CLASS, "scale_rotate_translate(scale, rotation, translate)"},
    {NULL},
};

static PyType_Slot pymathF32Mat4_Slots[] = {
    {Py_tp_new,              pymathF32Mat4_New},
    {Py_tp_repr,             pymathF32Mat4_Repr},
    {Py_tp_members,          pymathF32Mat4_Members},
    {Py_tp_getset,           pymathF32Mat4_GetSet},
    {Py_tp_methods,          pymathF32Mat4_Methods},
    {Py_nb_invert,           pymathF32Mat4_Invert},
    {Py_nb_matrix_multiply,  pymathF32Mat4_MatMul},
    {Py_nb_inplace_matrix_multiply, pymathF32Mat4_IMatMul},
    {Py_tp_dealloc,          pymathF32Mat4_Free},
    {Py_tp_richcompare,      pymathF32Mat4_Compare},
    {Py_sq_length,           pymathF32Mat4_Length},
    {Py_sq_item,             pymathF32Mat4_Item},
    {Py_sq_ass_item,         pymathF32Mat4_AssignItem},
    {Py_bf_getbuffer,        pymathF32Mat4_GetBuffer},
    {Py_bf_releasebuffer,    pymathF32Mat4_ReleaseBuffer},
    {Py_tp_doc,              "f32mat4(m11=1, ..., m44=1): identity by default"},
    {0, NULL},
};

static PyType_Spec pymathF32Mat4_Spec = {
    .name      = "jora.math.f32mat4",
    .basicsize = sizeof(pymathF32Mat4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF32Mat4_Slots,
};

int pymathF32Mat4_Define(PyObject* module) {
    if (!pymathF32Mat4_Type)
        pymathF32Mat4_Type = (PyTypeObject*)PyType_FromSpec(&pymathF32Mat4_Spec);
    if (!pymathF32Mat4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32mat4", (PyObject*)pymathF32Mat4_Type);
}
