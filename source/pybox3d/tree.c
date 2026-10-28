#include <gen.h>

// A Box3D dynamic tree of boxes, on its own (the world keeps its own trees).
PyTypeObject* pyb3DynamicTree_Type = NULL;

#define PYB3_FAST (PyCFunction)(void (*)(void))

typedef struct {
    PyObject_HEAD

    b3DynamicTree tree;
    bool          alive;
} pyb3Tree;

static b3DynamicTree* pyb3_Tree(PyObject* self) {
    pyb3Tree* tree = (pyb3Tree*)self;
    if (!tree->alive) {
        PyErr_SetString(PyExc_RuntimeError, "the tree is destroyed");
        return NULL;
    }
    return &tree->tree;
}

static void pyb3Tree_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    if (((pyb3Tree*)self)->alive)
        b3DynamicTree_Destroy(&((pyb3Tree*)self)->tree);
    PyObject_Free(self);
    Py_DECREF(type);
}

static PyObject* pyb3_TreeTake(b3DynamicTree tree) {
    pyb3Tree* self = (pyb3Tree*)PyType_GenericAlloc(pyb3DynamicTree_Type, 0);
    if (!self) {
        b3DynamicTree_Destroy(&tree);
        return NULL;
    }
    self->tree  = tree;
    self->alive = true;
    return (PyObject*)self;
}

// create_dynamic_tree(proxy_capacity=16) -> DynamicTree
static PyObject* pyb3_CreateDynamicTree(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int capacity = 16;
    if (jora_Positional("create_dynamic_tree", nargs, 0, 1) < 0 || (nargs && jora_Int(args[0], &capacity) < 0))
        return NULL;
    return pyb3_TreeTake(b3DynamicTree_Create(capacity));
}

// load_dynamic_tree(path, scale=1) -> DynamicTree
static PyObject* pyb3_LoadDynamicTree(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    const char* path  = NULL;
    float       scale = 1.0f;
    if (jora_Positional("load_dynamic_tree", nargs, 1, 2) < 0 || pyb3_ToString(args[0], &path) < 0 || !path ||
        (nargs > 1 && jora_Float(args[1], &scale) < 0)) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "load_dynamic_tree() needs a path");
        return NULL;
    }
    return pyb3_TreeTake(b3DynamicTree_Load(path, scale));
}

static PyObject* pyb3Tree_Destroy(PyObject* self, PyObject* unused) {
    if (((pyb3Tree*)self)->alive)
        b3DynamicTree_Destroy(&((pyb3Tree*)self)->tree);
    ((pyb3Tree*)self)->alive = false;
    Py_RETURN_NONE;
}

static int pyb3_Proxy(b3DynamicTree* tree, PyObject* value, int* proxy) {
    if (jora_Int(value, proxy) < 0)
        return -1;
    if (*proxy < 0 || *proxy >= tree->nodeCapacity) {
        PyErr_Format(PyExc_ValueError, "no proxy %d", *proxy);
        return -1;
    }
    return 0;
}

// create_proxy(aabb, category_bits=DEFAULT_CATEGORY_BITS, user_data=0) -> proxy id
static PyObject* pyb3Tree_CreateProxy(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    b3AABB         box;
    uint64_t       bits = B3_DEFAULT_CATEGORY_BITS, data = 0;
    if (!tree || jora_Positional("create_proxy", nargs, 1, 3) < 0 || pyb3_ToAABB(args[0], &box) < 0 ||
        (nargs > 1 && pyb3_ToU64(args[1], &bits) < 0) || (nargs > 2 && pyb3_ToU64(args[2], &data) < 0))
        return NULL;
    return PyLong_FromLong(b3DynamicTree_CreateProxy(tree, box, bits, data));
}

static PyObject* pyb3Tree_DestroyProxy(PyObject* self, PyObject* argument) {
    b3DynamicTree* tree = pyb3_Tree(self);
    int            proxy;
    if (!tree || pyb3_Proxy(tree, argument, &proxy) < 0)
        return NULL;
    b3DynamicTree_DestroyProxy(tree, proxy);
    Py_RETURN_NONE;
}

// move_proxy(proxy, aabb) and enlarge_proxy(proxy, aabb)
static PyObject* pyb3Tree_Box(PyObject* self, PyObject* const* args, Py_ssize_t nargs, const char* name, bool enlarge) {
    b3DynamicTree* tree = pyb3_Tree(self);
    int            proxy;
    b3AABB         box;
    if (!tree || jora_Positional(name, nargs, 2, 2) < 0 || pyb3_Proxy(tree, args[0], &proxy) < 0 || pyb3_ToAABB(args[1], &box) < 0)
        return NULL;
    if (enlarge)
        b3DynamicTree_EnlargeProxy(tree, proxy, box);
    else
        b3DynamicTree_MoveProxy(tree, proxy, box);
    Py_RETURN_NONE;
}

static PyObject* pyb3Tree_MoveProxy(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyb3Tree_Box(self, args, nargs, "move_proxy", false);
}

static PyObject* pyb3Tree_EnlargeProxy(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyb3Tree_Box(self, args, nargs, "enlarge_proxy", true);
}

static PyObject* pyb3Tree_SetCategoryBits(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    int            proxy;
    uint64_t       bits;
    if (!tree || jora_Positional("set_category_bits", nargs, 2, 2) < 0 || pyb3_Proxy(tree, args[0], &proxy) < 0 ||
        pyb3_ToU64(args[1], &bits) < 0)
        return NULL;
    b3DynamicTree_SetCategoryBits(tree, proxy, bits);
    Py_RETURN_NONE;
}

static PyObject* pyb3Tree_GetCategoryBits(PyObject* self, PyObject* argument) {
    b3DynamicTree* tree = pyb3_Tree(self);
    int            proxy;
    if (!tree || pyb3_Proxy(tree, argument, &proxy) < 0)
        return NULL;
    return PyLong_FromUnsignedLongLong(b3DynamicTree_GetCategoryBits(tree, proxy));
}

// queries --------------------------------------------------------------------------------------

typedef struct {
    PyObject* callable;
    bool      failed;
} pyb3TreeQuery;

static bool pyb3_OnTreeQuery(int proxy, uint64_t data, void* context) {
    pyb3TreeQuery* query = context;
    if (query->failed)
        return false;
    PyObject* result = PyObject_CallFunction(query->callable, "iK", proxy, (unsigned long long)data);
    int       go     = result ? PyObject_IsTrue(result) : -1;
    Py_XDECREF(result);
    if (go < 0) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return false;
    }
    return go != 0;
}

static float pyb3_Clip(pyb3TreeQuery* query, PyObject* result) {
    double clip = result ? PyFloat_AsDouble(result) : -1.0;
    Py_XDECREF(result);
    if (!result || (clip == -1.0 && PyErr_Occurred())) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return 0.0f;
    }
    return (float)clip;
}

static float pyb3_OnTreeClosest(float distance, int proxy, uint64_t data, void* context) {
    pyb3TreeQuery* query = context;
    if (query->failed)
        return 0.0f;
    return pyb3_Clip(query, PyObject_CallFunction(query->callable, "diK", (double)distance, proxy, (unsigned long long)data));
}

static float pyb3_OnTreeRay(const b3RayCastInput* input, int proxy, uint64_t data, void* context) {
    pyb3TreeQuery* query = context;
    if (query->failed)
        return 0.0f;
    return pyb3_Clip(query, PyObject_CallFunction(query->callable, "NiK", pyb3_FromRayCastInput(input), proxy, (unsigned long long)data));
}

static float pyb3_OnTreeBox(const b3BoxCastInput* input, int proxy, uint64_t data, void* context) {
    pyb3TreeQuery* query = context;
    if (query->failed)
        return 0.0f;
    return pyb3_Clip(query, PyObject_CallFunction(query->callable, "NiK", pyb3_FromBoxCastInput(input), proxy, (unsigned long long)data));
}

static int pyb3_Mask(PyObject* const* args, Py_ssize_t nargs, Py_ssize_t at, uint64_t* mask, bool* all) {
    return pyb3_ToU64(args[at], mask) < 0 || pyb3_ToBool(args[at + 1], all) < 0 ? -1 : 0;
}

// query(aabb, mask_bits, require_all_bits, callback(proxy, user_data) -> continue) -> TreeStats
static PyObject* pyb3Tree_Query(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    b3AABB         box;
    uint64_t       mask;
    bool           all;
    if (!tree || jora_Positional("query", nargs, 4, 4) < 0 || pyb3_ToAABB(args[0], &box) < 0 || pyb3_Mask(args, nargs, 1, &mask, &all) < 0)
        return NULL;
    pyb3TreeQuery query = {args[3], false};
    b3TreeStats   stats = b3DynamicTree_Query(tree, box, mask, all, pyb3_OnTreeQuery, &query);
    return pyb3_Check() < 0 ? NULL : pyb3_FromTreeStats(&stats);
}

// query_closest(point, mask_bits, require_all_bits, callback(distance_sqr, proxy, user_data) -> distance_sqr,
//               min_distance_sqr=inf) -> (TreeStats, min_distance_sqr)
static PyObject* pyb3Tree_QueryClosest(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    b3Vec3         point;
    uint64_t       mask;
    bool           all;
    float          best = INFINITY;
    if (!tree || jora_Positional("query_closest", nargs, 4, 5) < 0 || pyb3_ToVec3(args[0], &point) < 0 ||
        pyb3_Mask(args, nargs, 1, &mask, &all) < 0 || (nargs > 4 && jora_Float(args[4], &best) < 0))
        return NULL;
    pyb3TreeQuery query = {args[3], false};
    b3TreeStats   stats = b3DynamicTree_QueryClosest(tree, point, mask, all, pyb3_OnTreeClosest, &query, &best);
    return pyb3_Check() < 0 ? NULL : Py_BuildValue("(Nd)", pyb3_FromTreeStats(&stats), (double)best);
}

// ray_cast(input: RayCastInput, mask_bits, require_all_bits, callback(input, proxy, user_data) -> fraction) -> TreeStats
static PyObject* pyb3Tree_RayCast(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree*  tree = pyb3_Tree(self);
    b3RayCastInput  input;
    uint64_t        mask;
    bool            all;
    pyb3Cleanup     cleanup = {0};
    if (!tree || jora_Positional("ray_cast", nargs, 4, 4) < 0 || pyb3_ToRayCastInput(args[0], &input, &cleanup) < 0 ||
        pyb3_Mask(args, nargs, 1, &mask, &all) < 0)
        return NULL;
    pyb3TreeQuery query = {args[3], false};
    b3TreeStats   stats = b3DynamicTree_RayCast(tree, &input, mask, all, pyb3_OnTreeRay, &query);
    return pyb3_Check() < 0 ? NULL : pyb3_FromTreeStats(&stats);
}

// box_cast(input: BoxCastInput, mask_bits, require_all_bits, callback(input, proxy, user_data) -> fraction) -> TreeStats
static PyObject* pyb3Tree_BoxCast(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    b3BoxCastInput input;
    uint64_t       mask;
    bool           all;
    pyb3Cleanup    cleanup = {0};
    if (!tree || jora_Positional("box_cast", nargs, 4, 4) < 0 || pyb3_ToBoxCastInput(args[0], &input, &cleanup) < 0 ||
        pyb3_Mask(args, nargs, 1, &mask, &all) < 0)
        return NULL;
    pyb3TreeQuery query = {args[3], false};
    b3TreeStats   stats = b3DynamicTree_BoxCast(tree, &input, mask, all, pyb3_OnTreeBox, &query);
    return pyb3_Check() < 0 ? NULL : pyb3_FromTreeStats(&stats);
}

static PyObject* pyb3Tree_Rebuild(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3DynamicTree* tree = pyb3_Tree(self);
    bool           full = false;
    if (!tree || jora_Positional("rebuild", nargs, 0, 1) < 0 || (nargs && pyb3_ToBool(args[0], &full) < 0))
        return NULL;
    return PyLong_FromLong(b3DynamicTree_Rebuild(tree, full));
}

static PyObject* pyb3Tree_Validate(PyObject* self, PyObject* unused) {
    b3DynamicTree* tree = pyb3_Tree(self);
    if (!tree)
        return NULL;
    b3DynamicTree_Validate(tree);
    Py_RETURN_NONE;
}

static PyObject* pyb3Tree_Save(PyObject* self, PyObject* argument) {
    b3DynamicTree* tree = pyb3_Tree(self);
    const char*    path = NULL;
    if (!tree || pyb3_ToString(argument, &path) < 0)
        return NULL;
    b3DynamicTree_Save(tree, path);
    Py_RETURN_NONE;
}

static PyObject* pyb3Tree_Get(PyObject* self, void* closure) {
    b3DynamicTree* tree = pyb3_Tree(self);
    if (!tree)
        return NULL;
    switch ((int)(intptr_t)closure) {
        case 0:  return PyLong_FromLong(b3DynamicTree_GetHeight(tree));
        case 1:  return PyFloat_FromDouble(b3DynamicTree_GetAreaRatio(tree));
        case 2:  return pyb3_FromAABB(b3DynamicTree_GetRootBounds(tree));
        case 3:  return PyLong_FromLong(b3DynamicTree_GetProxyCount(tree));
        default: return PyLong_FromLong(b3DynamicTree_GetByteCount(tree));
    }
}

static PyGetSetDef pyb3Tree_GetSet[] = {
    {"height",      pyb3Tree_Get, NULL, NULL, (void*)0},
    {"area_ratio",  pyb3Tree_Get, NULL, NULL, (void*)1},
    {"root_bounds", pyb3Tree_Get, NULL, NULL, (void*)2},
    {"proxy_count", pyb3Tree_Get, NULL, NULL, (void*)3},
    {"byte_count",  pyb3Tree_Get, NULL, NULL, (void*)4},
    {NULL},
};

static PyMethodDef pyb3Tree_Methods[] = {
    {"destroy",           pyb3Tree_Destroy,                   METH_NOARGS,   "destroy()"},
    {"create_proxy",      PYB3_FAST pyb3Tree_CreateProxy,     METH_FASTCALL, "create_proxy(aabb, category_bits=DEFAULT_CATEGORY_BITS, user_data=0) -> int"},
    {"destroy_proxy",     pyb3Tree_DestroyProxy,              METH_O,        "destroy_proxy(proxy)"},
    {"move_proxy",        PYB3_FAST pyb3Tree_MoveProxy,       METH_FASTCALL, "move_proxy(proxy, aabb)"},
    {"enlarge_proxy",     PYB3_FAST pyb3Tree_EnlargeProxy,    METH_FASTCALL, "enlarge_proxy(proxy, aabb)"},
    {"set_category_bits", PYB3_FAST pyb3Tree_SetCategoryBits, METH_FASTCALL, "set_category_bits(proxy, bits)"},
    {"get_category_bits", pyb3Tree_GetCategoryBits,           METH_O,        "get_category_bits(proxy) -> int"},
    {"query",             PYB3_FAST pyb3Tree_Query,           METH_FASTCALL, "query(aabb, mask_bits, require_all_bits, callback(proxy, user_data) -> continue) -> TreeStats"},
    {"query_closest",     PYB3_FAST pyb3Tree_QueryClosest,    METH_FASTCALL, "query_closest(point, mask_bits, require_all_bits, callback, min_distance_sqr=inf) -> (TreeStats, float)"},
    {"ray_cast",          PYB3_FAST pyb3Tree_RayCast,         METH_FASTCALL, "ray_cast(input, mask_bits, require_all_bits, callback(input, proxy, user_data) -> fraction) -> TreeStats"},
    {"box_cast",          PYB3_FAST pyb3Tree_BoxCast,         METH_FASTCALL, "box_cast(input, mask_bits, require_all_bits, callback(input, proxy, user_data) -> fraction) -> TreeStats"},
    {"rebuild",           PYB3_FAST pyb3Tree_Rebuild,         METH_FASTCALL, "rebuild(full_build=False) -> int"},
    {"validate",          pyb3Tree_Validate,                  METH_NOARGS,   "validate()"},
    {"save",              pyb3Tree_Save,                      METH_O,        "save(path)"},
    {NULL},
};

static PyType_Slot pyb3Tree_Slots[] = {
    {Py_tp_dealloc, pyb3Tree_Del},
    {Py_tp_getset,  pyb3Tree_GetSet},
    {Py_tp_methods, pyb3Tree_Methods},
    {Py_tp_doc,     "A bounding volume hierarchy of boxes; create_dynamic_tree()."},
    {0, NULL},
};

static PyType_Spec pyb3Tree_Spec = {
    .name      = "jora.box3d.DynamicTree",
    .basicsize = sizeof(pyb3Tree),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyb3Tree_Slots,
};

static PyMethodDef pyb3Tree_Functions[] = {
    {"create_dynamic_tree", PYB3_FAST pyb3_CreateDynamicTree, METH_FASTCALL, "create_dynamic_tree(proxy_capacity=16) -> DynamicTree"},
    {"load_dynamic_tree",   PYB3_FAST pyb3_LoadDynamicTree,   METH_FASTCALL, "load_dynamic_tree(path, scale=1) -> DynamicTree"},
    {NULL},
};

int pyb3Tree_Define(PyObject* module) {
    if (!pyb3DynamicTree_Type && !(pyb3DynamicTree_Type = (PyTypeObject*)PyType_FromSpec(&pyb3Tree_Spec)))
        return -1;
    if (PyModule_AddObjectRef(module, "DynamicTree", (PyObject*)pyb3DynamicTree_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyb3Tree_Functions);
}
