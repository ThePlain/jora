#include <mat4.h>
#include <quat.h>
#include <vec3.h>
#include <vec4.h>

PyTypeObject* pymathMat4_Type = NULL;

#define pymathMat4_Twin NULL

PYMATH_FLOATS(pymathMat4, 4 * 4)

#define M(m, i, j) (m)[(i) * 4 + (j)]

static PyObject* pymathMat4_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"m11", "m12", "m13", "m14", "m21", "m22", "m23", "m24",
                               "m31", "m32", "m33", "m34", "m41", "m42", "m43", "m44", NULL};
    double m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddddddddddddddd:f32mat4", keywords,
                                     &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7],
                                     &m[8], &m[9], &m[10], &m[11], &m[12], &m[13], &m[14], &m[15]))
        return NULL;
    return pymath_Make(type, 16, m);
}

static PyObject* pymathMat4_Repr(PyObject* self) {
    const float* m = pymath_Values(self);
    char         text[16 * 32];
    int          length = 0;
    for (int i = 0; i < 4; ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, "    %.4f, %.4f, %.4f, %.4f,\n",
                           (double)M(m, i, 0), (double)M(m, i, 1), (double)M(m, i, 2), (double)M(m, i, 3));
    return PyUnicode_FromFormat("f32mat4(\n%s)", text);
}

// Maps x in [x, x + w] to [-1, 1], y in [y, y + h] to [1, -1] (y down on screen), z in [near, far]
// to [-1, 1].
static PyObject* pymathMat4_Orthographic(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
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
    return pymath_Make((PyTypeObject*)cls, 16, m);
}

// fov in degrees, vertical. Left-handed, w = z: z in [near, far] to [0, 1] after the divide.
static PyObject* pymathMat4_Perspective(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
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
    return pymath_Make((PyTypeObject*)cls, 16, m);
}

static PyObject* pymathMat4_ScaleRotateTranslate(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    const char* name = "scale_rotate_translate";
    if (jora_Positional(name, nargs, 3, 3) < 0 || jora_Instance(name, 1, args[0], pymathVec3_Type) < 0 ||
        jora_Instance(name, 2, args[1], pymathQuat_Type) < 0 || jora_Instance(name, 3, args[2], pymathVec3_Type) < 0)
        return NULL;
    PyObject* scale     = args[0];
    PyObject* rotation  = args[1];
    PyObject* translate = args[2];
    const float* q = pymath_Values(rotation);
    const float* s = pymath_Values(scale);
    const float* t = pymath_Values(translate);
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
    return pymath_Make((PyTypeObject*)cls, 16, m);
}

// The cofactors of `a` (transposed: the adjugate) into c; returns the determinant.
static double pymathMat4_Adjugate(const double* a, double* c) {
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
static PyObject* pymathMat4_Invert(PyObject* self) {
    double a[16], c[16];
    for (int i = 0; i < 16; ++i)
        a[i] = pymath_Values(self)[i];
    double det = pymathMat4_Adjugate(a, c);
    if (det == 0.0 || !isfinite(det)) {
        PyErr_SetString(PyExc_ValueError, "matrix is singular");
        return NULL;
    }
    for (int i = 0; i < 16; ++i)
        c[i] /= det;
    return pymath_Make(pymathMat4_Type, 16, c);
}

// The inverse of an affine matrix whose axis rows are mutually orthogonal (a rotation times any
// scale, no shear), unchecked: the caller knows. Row i of length s becomes column i over s^2, the
// translation is moved back through the new rows.
static PyObject* pymathMat4_OrthogonalInverse(PyObject* self, PyObject* unused) {
    const float* m = pymath_Values(self);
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
    return pymath_Make(pymathMat4_Type, 16, out);
}

// Laplace over the 2x2 minors of the first two rows and of the last two: 12 minors, not 16 cofactors.
static PyObject* pymathMat4_GetDet(PyObject* self, void* closure) {
    double a[16];
    for (int i = 0; i < 16; ++i)
        a[i] = pymath_Values(self)[i];
    double s0 = a[0] * a[5] - a[4] * a[1], s1 = a[0] * a[6] - a[4] * a[2], s2 = a[0] * a[7] - a[4] * a[3];
    double s3 = a[1] * a[6] - a[5] * a[2], s4 = a[1] * a[7] - a[5] * a[3], s5 = a[2] * a[7] - a[6] * a[3];
    double c0 = a[8] * a[13] - a[12] * a[9], c1 = a[8] * a[14] - a[12] * a[10], c2 = a[8] * a[15] - a[12] * a[11];
    double c3 = a[9] * a[14] - a[13] * a[10], c4 = a[9] * a[15] - a[13] * a[11], c5 = a[10] * a[15] - a[14] * a[11];
    return PyFloat_FromDouble(s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0);
}

static PyObject* pymathMat4_Transposed(PyObject* self, PyObject* unused) {
    const float* m = pymath_Values(self);
    double       out[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            M(out, i, j) = M(m, j, i);
    return pymath_Make(pymathMat4_Type, 16, out);
}

// a @ b: row k of the result is row k of b carried through a.
static void pymathMat4_Product(const float* a, const float* b, double* out) {
    for (int k = 0; k < 4; ++k)
        for (int c = 0; c < 4; ++c)
            out[k * 4 + c] = (double)M(b, k, 0) * M(a, 0, c) + (double)M(b, k, 1) * M(a, 1, c) +
                             (double)M(b, k, 2) * M(a, 2, c) + (double)M(b, k, 3) * M(a, 3, c);
}

// a @ b applies b, then a: (a @ b) @ v == a @ (b @ v). A vec3 is a point (w = 1, no divide),
// a vec4 is taken whole.
static PyObject* pymathMat4_MatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathMat4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* m = pymath_Values(left);
    if (Py_IS_TYPE(right, pymathVec3_Type)) {
        const float* v = pymath_Values(right);
        double       out[3];
        for (int c = 0; c < 3; ++c)
            out[c] = (double)v[0] * M(m, 0, c) + (double)v[1] * M(m, 1, c) + (double)v[2] * M(m, 2, c) + M(m, 3, c);
        return pymath_Make(pymathVec3_Type, 3, out);
    }
    if (Py_IS_TYPE(right, pymathVec4_Type)) {
        const float* v = pymath_Values(right);
        double       out[4];
        for (int c = 0; c < 4; ++c)
            out[c] = (double)v[0] * M(m, 0, c) + (double)v[1] * M(m, 1, c) + (double)v[2] * M(m, 2, c) + (double)v[3] * M(m, 3, c);
        return pymath_Make(pymathVec4_Type, 4, out);
    }
    if (Py_IS_TYPE(right, pymathMat4_Type)) {
        double out[16];
        pymathMat4_Product(m, pymath_Values(right), out);
        return pymath_Make(pymathMat4_Type, 16, out);
    }
    Py_RETURN_NOTIMPLEMENTED;
}

// a @= b: a becomes a @ b in place (b a matrix).
static PyObject* pymathMat4_IMatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathMat4_Type) || !Py_IS_TYPE(right, pymathMat4_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double out[16];
    pymathMat4_Product(pymath_Values(left), pymath_Values(right), out);
    for (int i = 0; i < 16; ++i)
        pymath_Values(left)[i] = (float)out[i];
    return Py_NewRef(left);
}

// c1..c4: the stored rows (m11..m14, ...), r1..r4: the stored columns (m11, m21, m31, m41, ...).
static PyObject* pymathMat4_GetLine(PyObject* self, void* closure) {
    const float* m     = pymath_Values(self);
    int          which = (int)(intptr_t)closure;
    int          index = which & 3;
    double       v[4];
    for (int k = 0; k < 4; ++k)
        v[k] = which < 4 ? M(m, index, k) : M(m, k, index);
    return pymath_Make(pymathVec4_Type, 4, v);
}

#define PYMATH_M(i, j) {"m" #i #j, Py_T_FLOAT, offsetof(pymathMat4, v[((i) - 1) * 4 + (j) - 1]), 0, NULL}

static PyMemberDef pymathMat4_Members[] = {
    PYMATH_M(1, 1), PYMATH_M(1, 2), PYMATH_M(1, 3), PYMATH_M(1, 4),
    PYMATH_M(2, 1), PYMATH_M(2, 2), PYMATH_M(2, 3), PYMATH_M(2, 4),
    PYMATH_M(3, 1), PYMATH_M(3, 2), PYMATH_M(3, 3), PYMATH_M(3, 4),
    PYMATH_M(4, 1), PYMATH_M(4, 2), PYMATH_M(4, 3), PYMATH_M(4, 4),
    {NULL},
};

static PyGetSetDef pymathMat4_GetSet[] = {
    {"det", pymathMat4_GetDet, NULL, "the determinant", NULL},
    {"c1", pymathMat4_GetLine, NULL, "(m11, m12, m13, m14)", (void*)0},
    {"c2", pymathMat4_GetLine, NULL, "(m21, m22, m23, m24)", (void*)1},
    {"c3", pymathMat4_GetLine, NULL, "(m31, m32, m33, m34)", (void*)2},
    {"c4", pymathMat4_GetLine, NULL, "(m41, m42, m43, m44)", (void*)3},
    {"r1", pymathMat4_GetLine, NULL, "(m11, m21, m31, m41)", (void*)4},
    {"r2", pymathMat4_GetLine, NULL, "(m12, m22, m32, m42)", (void*)5},
    {"r3", pymathMat4_GetLine, NULL, "(m13, m23, m33, m43)", (void*)6},
    {"r4", pymathMat4_GetLine, NULL, "(m14, m24, m34, m44)", (void*)7},
    {NULL},
};

static PyMethodDef pymathMat4_Methods[] = {
    {"copy",                   pymathMat4_Copy,                  METH_NOARGS,               "copy()"},
    {"transposed",             pymathMat4_Transposed,            METH_NOARGS,               "transposed()"},
    {"orthogonal_inverse",     pymathMat4_OrthogonalInverse,     METH_NOARGS,
        "orthogonal_inverse(): the inverse of rotation x scale x translation, no shear; unchecked"},
    {"orthographic",           (PyCFunction)(void (*)(void))pymathMat4_Orthographic,          METH_FASTCALL | METH_CLASS, "orthographic(x, y, w, h, near, far)"},
    {"perspective",            (PyCFunction)(void (*)(void))pymathMat4_Perspective,           METH_FASTCALL | METH_CLASS, "perspective(fov, aspect, near, far): fov in degrees"},
    {"scale_rotate_translate", (PyCFunction)(void (*)(void))pymathMat4_ScaleRotateTranslate, METH_FASTCALL | METH_CLASS, "scale_rotate_translate(scale, rotation, translate)"},
    {NULL},
};

static PyType_Slot pymathMat4_Slots[] = {
    {Py_tp_new,              pymathMat4_New},
    {Py_tp_repr,             pymathMat4_Repr},
    {Py_tp_members,          pymathMat4_Members},
    {Py_tp_getset,           pymathMat4_GetSet},
    {Py_tp_methods,          pymathMat4_Methods},
    {Py_nb_invert,           pymathMat4_Invert},
    {Py_nb_matrix_multiply,  pymathMat4_MatMul},
    {Py_nb_inplace_matrix_multiply, pymathMat4_IMatMul},
    {Py_tp_doc,              "f32mat4(m11=1, ..., m44=1): identity by default"},
    PYMATH_FLOATS_SLOTS(pymathMat4),
    {0, NULL},
};

static PyType_Spec pymathMat4_Spec = {
    .name      = "jora.math.f32mat4",
    .basicsize = sizeof(pymathMat4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathMat4_Slots,
};

int pymathMat4_Define(PyObject* module) {
    if (!pymathMat4_Type)
        pymathMat4_Type = (PyTypeObject*)PyType_FromSpec(&pymathMat4_Spec);
    if (!pymathMat4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32mat4", (PyObject*)pymathMat4_Type);
}
