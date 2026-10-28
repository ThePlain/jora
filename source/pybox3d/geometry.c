#include <gen.h>

// Hull, MeshData, HeightField and Compound own the Box3D data they wrap; shapes that read a mesh,
// height field or compound keep its object alive.

PyTypeObject* pyb3Hull_Type        = NULL;
PyTypeObject* pyb3MeshData_Type    = NULL;
PyTypeObject* pyb3HeightField_Type = NULL;
PyTypeObject* pyb3Compound_Type    = NULL;

#define PYB3_FAST (PyCFunction)(void (*)(void))

#define PYB3_GEOMETRY_DEL(Name, Destroy)                     \
    static void Name(PyObject* self) {                       \
        PyTypeObject* type = Py_TYPE(self);                  \
        if (((pyb3Geometry*)self)->data)                     \
            Destroy(((pyb3Geometry*)self)->data);            \
        PyObject_Free(self);                                 \
        Py_DECREF(type);                                     \
    }

PYB3_GEOMETRY_DEL(pyb3Hull_Del,        b3DestroyHull)
PYB3_GEOMETRY_DEL(pyb3MeshData_Del,    b3DestroyMesh)
PYB3_GEOMETRY_DEL(pyb3HeightField_Del, b3DestroyHeightField)
PYB3_GEOMETRY_DEL(pyb3Compound_Del,    b3DestroyCompound)

static PyObject* pyb3_Vectors(const b3Vec3* points, int count) {
    PyObject* tuple = PyTuple_New(count);
    for (int i = 0; tuple && i < count; ++i) {
        PyObject* point = pyb3_FromVec3(points[i]);
        if (!point)
            Py_CLEAR(tuple);
        else
            PyTuple_SetItem(tuple, i, point);
    }
    return tuple;
}

// Hull -------------------------------------------------------------------------------------------

#define PYB3_HULL(self) ((const b3HullData*)((pyb3Geometry*)(self))->data)

static PyObject* pyb3Hull_Get(PyObject* self, void* closure) {
    const b3HullData* hull = PYB3_HULL(self);
    switch ((int)(intptr_t)closure) {
        case 0: return PyLong_FromLong(hull->vertexCount);
        case 1: return PyLong_FromLong(hull->edgeCount);
        case 2: return PyLong_FromLong(hull->faceCount);
        case 3: return PyFloat_FromDouble(hull->volume);
        case 4: return PyFloat_FromDouble(hull->surfaceArea);
        case 5: return PyFloat_FromDouble(hull->innerRadius);
        case 6: return pyb3_FromVec3(hull->center);
        case 7: return pyb3_FromMatrix3(hull->centralInertia);
        case 8: return pyb3_FromAABB(hull->aabb);
        case 9: return pyb3_Vectors(b3GetHullPoints(hull), hull->vertexCount);
        default: {
            const b3Plane* planes = b3GetHullPlanes(hull);
            PyObject*      tuple  = PyTuple_New(hull->faceCount);
            for (int i = 0; tuple && i < hull->faceCount; ++i) {
                PyObject* plane = pyb3_FromPlane(planes[i]);
                if (!plane)
                    Py_CLEAR(tuple);
                else
                    PyTuple_SetItem(tuple, i, plane);
            }
            return tuple;
        }
    }
}

static PyObject* pyb3Hull_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Hull(vertices=%d, faces=%d)", PYB3_HULL(self)->vertexCount, PYB3_HULL(self)->faceCount);
}

static PyGetSetDef pyb3Hull_GetSet[] = {
    {"vertex_count",    pyb3Hull_Get, NULL, NULL, (void*)0},
    {"edge_count",      pyb3Hull_Get, NULL, NULL, (void*)1},
    {"face_count",      pyb3Hull_Get, NULL, NULL, (void*)2},
    {"volume",          pyb3Hull_Get, NULL, NULL, (void*)3},
    {"surface_area",    pyb3Hull_Get, NULL, NULL, (void*)4},
    {"inner_radius",    pyb3Hull_Get, NULL, NULL, (void*)5},
    {"center",          pyb3Hull_Get, NULL, NULL, (void*)6},
    {"central_inertia", pyb3Hull_Get, NULL, NULL, (void*)7},
    {"aabb",            pyb3Hull_Get, NULL, NULL, (void*)8},
    {"points",          pyb3Hull_Get, NULL, "the vertices", (void*)9},
    {"planes",          pyb3Hull_Get, NULL, "the face planes", (void*)10},
    {NULL},
};

static PyType_Slot pyb3Hull_Slots[] = {
    {Py_tp_dealloc, pyb3Hull_Del},
    {Py_tp_repr,    pyb3Hull_Repr},
    {Py_tp_getset,  pyb3Hull_GetSet},
    {Py_tp_doc,     "Convex hull data, owned; from create_hull(), make_box_hull(), create_cylinder(), ..."},
    {0, NULL},
};

// MeshData ---------------------------------------------------------------------------------------

#define PYB3_MESH(self) ((const b3MeshData*)((pyb3Geometry*)(self))->data)

static PyObject* pyb3MeshData_Get(PyObject* self, void* closure) {
    const b3MeshData* mesh = PYB3_MESH(self);
    switch ((int)(intptr_t)closure) {
        case 0:  return PyLong_FromLong(mesh->vertexCount);
        case 1:  return PyLong_FromLong(mesh->triangleCount);
        case 2:  return PyLong_FromLong(mesh->materialCount);
        case 3:  return PyFloat_FromDouble(mesh->surfaceArea);
        case 4:  return pyb3_FromAABB(mesh->bounds);
        case 5:  return PyLong_FromLong(mesh->degenerateCount);
        case 6:  return pyb3_Vectors(b3GetMeshVertices(mesh), mesh->vertexCount);
        default: {
            const b3MeshTriangle* triangles = b3GetMeshTriangles(mesh);
            PyObject*             tuple     = PyTuple_New(mesh->triangleCount);
            for (int i = 0; tuple && i < mesh->triangleCount; ++i) {
                PyObject* t = Py_BuildValue("(iii)", triangles[i].index1, triangles[i].index2, triangles[i].index3);
                if (!t)
                    Py_CLEAR(tuple);
                else
                    PyTuple_SetItem(tuple, i, t);
            }
            return tuple;
        }
    }
}

static PyObject* pyb3MeshData_Repr(PyObject* self) {
    return PyUnicode_FromFormat("MeshData(vertices=%d, triangles=%d)", PYB3_MESH(self)->vertexCount, PYB3_MESH(self)->triangleCount);
}

static PyGetSetDef pyb3MeshData_GetSet[] = {
    {"vertex_count",     pyb3MeshData_Get, NULL, NULL, (void*)0},
    {"triangle_count",   pyb3MeshData_Get, NULL, NULL, (void*)1},
    {"material_count",   pyb3MeshData_Get, NULL, NULL, (void*)2},
    {"surface_area",     pyb3MeshData_Get, NULL, NULL, (void*)3},
    {"bounds",           pyb3MeshData_Get, NULL, NULL, (void*)4},
    {"degenerate_count", pyb3MeshData_Get, NULL, NULL, (void*)5},
    {"vertices",         pyb3MeshData_Get, NULL, NULL, (void*)6},
    {"triangles",        pyb3MeshData_Get, NULL, "(i1, i2, i3) per triangle", (void*)7},
    {NULL},
};

static PyType_Slot pyb3MeshData_Slots[] = {
    {Py_tp_dealloc, pyb3MeshData_Del},
    {Py_tp_repr,    pyb3MeshData_Repr},
    {Py_tp_getset,  pyb3MeshData_GetSet},
    {Py_tp_doc,     "Triangle mesh data, owned; from create_mesh(), create_grid_mesh(), ..."},
    {0, NULL},
};

// HeightField -------------------------------------------------------------------------------------

#define PYB3_FIELD(self) ((const b3HeightFieldData*)((pyb3Geometry*)(self))->data)

static PyObject* pyb3HeightField_Get(PyObject* self, void* closure) {
    const b3HeightFieldData* field = PYB3_FIELD(self);
    switch ((int)(intptr_t)closure) {
        case 0:  return PyLong_FromLong(field->columnCount);
        case 1:  return PyLong_FromLong(field->rowCount);
        case 2:  return pyb3_FromVec3(field->scale);
        case 3:  return PyFloat_FromDouble(field->minHeight);
        case 4:  return PyFloat_FromDouble(field->maxHeight);
        case 5:  return pyb3_FromAABB(field->aabb);
        default: return PyBool_FromLong(field->clockwise);
    }
}

static PyGetSetDef pyb3HeightField_GetSet[] = {
    {"column_count", pyb3HeightField_Get, NULL, NULL, (void*)0},
    {"row_count",    pyb3HeightField_Get, NULL, NULL, (void*)1},
    {"scale",        pyb3HeightField_Get, NULL, NULL, (void*)2},
    {"min_height",   pyb3HeightField_Get, NULL, NULL, (void*)3},
    {"max_height",   pyb3HeightField_Get, NULL, NULL, (void*)4},
    {"aabb",         pyb3HeightField_Get, NULL, NULL, (void*)5},
    {"clockwise",    pyb3HeightField_Get, NULL, NULL, (void*)6},
    {NULL},
};

static PyType_Slot pyb3HeightField_Slots[] = {
    {Py_tp_dealloc, pyb3HeightField_Del},
    {Py_tp_getset,  pyb3HeightField_GetSet},
    {Py_tp_doc,     "Height field data, owned; from create_height_field(), create_grid(), ..."},
    {0, NULL},
};

// Compound ---------------------------------------------------------------------------------------

static PyObject* pyb3Compound_Get(PyObject* self, void* closure) {
    const b3CompoundData* compound = ((pyb3Geometry*)self)->data;
    switch ((int)(intptr_t)closure) {
        case 0:  return PyLong_FromLong(compound->capsuleCount);
        case 1:  return PyLong_FromLong(compound->hullCount);
        case 2:  return PyLong_FromLong(compound->meshCount);
        case 3:  return PyLong_FromLong(compound->sphereCount);
        default: return PyLong_FromLong(compound->materialCount);
    }
}

static PyGetSetDef pyb3Compound_GetSet[] = {
    {"capsule_count",  pyb3Compound_Get, NULL, NULL, (void*)0},
    {"hull_count",     pyb3Compound_Get, NULL, NULL, (void*)1},
    {"mesh_count",     pyb3Compound_Get, NULL, NULL, (void*)2},
    {"sphere_count",   pyb3Compound_Get, NULL, NULL, (void*)3},
    {"material_count", pyb3Compound_Get, NULL, NULL, (void*)4},
    {NULL},
};

static PyType_Slot pyb3Compound_Slots[] = {
    {Py_tp_dealloc, pyb3Compound_Del},
    {Py_tp_getset,  pyb3Compound_GetSet},
    {Py_tp_doc,     "Compound data (spheres, capsules, hulls, meshes), owned; from create_compound()."},
    {0, NULL},
};

// factories --------------------------------------------------------------------------------------

// create_hull(points, max_vertex_count=64) -> Hull
static PyObject* pyb3_CreateHull(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Vec3*     points  = NULL;
    int         count   = 0;
    int         most    = 64;
    pyb3Cleanup cleanup = {0};
    PyObject*   result  = NULL;
    if (jora_Positional("create_hull", nargs, 1, 2) == 0 && pyb3_ToPoints(args[0], &points, &count, &cleanup) == 0 &&
        (nargs < 2 || jora_Int(args[1], &most) == 0)) {
        if (count < 4)
            PyErr_SetString(PyExc_ValueError, "a hull needs at least 4 points");
        else
        {
            b3HullData* hull = NULL;
            Py_BEGIN_ALLOW_THREADS                          // quickhull over what cleanup holds
            hull = b3CreateHull(points, count, most);
            Py_END_ALLOW_THREADS
            result = pyb3_HullTake(hull);
        }
    }
    pyb3_Release(&cleanup);
    return result;
}

// Ints from a buffer of int32 (or uint8 with `bytes`) or a sequence.
static int pyb3_Indices(PyObject* value, void** out, int* count, int width, pyb3Cleanup* cleanup) {
    if (PyObject_CheckBuffer(value)) {
        Py_buffer view;
        if (PyObject_GetBuffer(value, &view, PyBUF_FORMAT | PyBUF_C_CONTIGUOUS) < 0)
            return -1;
        const char* format = view.format ? view.format : "B";
        bool        ok     = view.itemsize == width && (width == 1 ? strchr("Bbc", format[0]) != NULL : strchr("iIl", format[0]) != NULL);
        if (!ok) {
            PyBuffer_Release(&view);
            PyErr_Format(PyExc_TypeError, "expected a buffer of %s", width == 1 ? "uint8" : "int32");
            return -1;
        }
        *count = (int)(view.len / width);
        *out   = pyb3_Keep(cleanup, (size_t)view.len);
        if (*out)
            memcpy(*out, view.buf, (size_t)view.len);
        PyBuffer_Release(&view);
        return *out ? 0 : -1;
    }
    PyObject* items = PySequence_Tuple(value);
    if (!items)
        return -1;
    int n  = (int)PyTuple_Size(items);
    *out   = pyb3_Keep(cleanup, (size_t)n * (size_t)width);
    int failed = *out ? 0 : -1;
    for (int i = 0; !failed && i < n; ++i) {
        int number = 0;
        failed     = jora_Int(PyTuple_GetItem(items, i), &number);
        if (width == 1)
            ((uint8_t*)*out)[i] = (uint8_t)number;
        else
            ((int32_t*)*out)[i] = number;
    }
    Py_DECREF(items);
    *count = n;
    return failed;
}

// create_mesh(vertices, indices, material_indices=None, weld_tolerance=0, weld_vertices=False,
//             use_median_split=False, identify_edges=True) -> MeshData
static PyObject* pyb3_CreateMesh(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"vertices", "indices", "material_indices", "weld_tolerance", "weld_vertices",
                                           "use_median_split", "identify_edges", NULL};
    PyObject*   given[7];
    b3MeshDef   def     = {0};
    pyb3Cleanup cleanup = {0};
    PyObject*   result  = NULL;
    def.identifyEdges   = true;
    int indexCount = 0, materialCount = 0;
    if (jora_Arguments("create_mesh", args, nargs, kwnames, keywords, 2, given) < 0)
        return NULL;
    if (pyb3_ToPoints(given[0], &def.vertices, &def.vertexCount, &cleanup) < 0 ||
        pyb3_Indices(given[1], (void**)&def.indices, &indexCount, 4, &cleanup) < 0 ||
        (given[2] && given[2] != Py_None && pyb3_Indices(given[2], (void**)&def.materialIndices, &materialCount, 1, &cleanup) < 0) ||
        (given[3] && jora_Float(given[3], &def.weldTolerance) < 0) || (given[4] && pyb3_ToBool(given[4], &def.weldVertices) < 0) ||
        (given[5] && pyb3_ToBool(given[5], &def.useMedianSplit) < 0) || (given[6] && pyb3_ToBool(given[6], &def.identifyEdges) < 0))
        goto done;
    if (indexCount % 3 || indexCount < 3 || def.vertexCount < 3) {
        PyErr_SetString(PyExc_ValueError, "a mesh needs 3+ vertices and whole triangles of indices");
        goto done;
    }
    def.triangleCount = indexCount / 3;
    if (def.materialIndices && materialCount != def.triangleCount) {
        PyErr_SetString(PyExc_ValueError, "one material index per triangle");
        goto done;
    }
    for (int i = 0; i < indexCount; ++i) {
        if (def.indices[i] < 0 || def.indices[i] >= def.vertexCount) {
            PyErr_Format(PyExc_ValueError, "index %d out of the %d vertices", def.indices[i], def.vertexCount);
            goto done;
        }
    }
    b3MeshData* mesh = NULL;
    Py_BEGIN_ALLOW_THREADS                                  // builds the BVH
    mesh = b3CreateMesh(&def, NULL, 0);
    Py_END_ALLOW_THREADS
    result = pyb3_MeshTake(mesh);
done:
    pyb3_Release(&cleanup);
    return result;
}

// create_height_field(heights, count_x, count_z, scale, material_indices=None, global_minimum_height=None,
//                     global_maximum_height=None, clockwise_winding=False) -> HeightField
static PyObject* pyb3_CreateHeightField(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"heights", "count_x", "count_z", "scale", "material_indices",
                                           "global_minimum_height", "global_maximum_height", "clockwise_winding", NULL};
    PyObject*        given[8];
    b3HeightFieldDef def     = {0};
    pyb3Cleanup      cleanup = {0};
    PyObject*        result  = NULL;
    int              heightCount = 0, materialCount = 0;
    if (jora_Arguments("create_height_field", args, nargs, kwnames, keywords, 4, given) < 0)
        return NULL;
    if (jora_Int(given[1], &def.countX) < 0 || jora_Int(given[2], &def.countZ) < 0 || pyb3_ToVec3(given[3], &def.scale) < 0 ||
        (given[7] && pyb3_ToBool(given[7], &def.clockwiseWinding) < 0))
        return NULL;
    if (def.countX < 2 || def.countZ < 2) {
        PyErr_SetString(PyExc_ValueError, "a height field needs 2+ grid lines each way");
        return NULL;
    }
    // heights: a float32 buffer or a sequence of numbers
    if (PyObject_CheckBuffer(given[0])) {
        Py_buffer view;
        if (PyObject_GetBuffer(given[0], &view, PyBUF_FORMAT | PyBUF_C_CONTIGUOUS) < 0)
            return NULL;
        if (!view.format || strcmp(view.format, "f") != 0) {
            PyBuffer_Release(&view);
            PyErr_SetString(PyExc_TypeError, "heights: a buffer of float32");
            return NULL;
        }
        heightCount = (int)(view.len / 4);
        def.heights = pyb3_Keep(&cleanup, (size_t)view.len);
        if (def.heights)
            memcpy(def.heights, view.buf, (size_t)view.len);
        PyBuffer_Release(&view);
        if (!def.heights)
            goto done;
    } else {
        PyObject* items = PySequence_Tuple(given[0]);
        if (!items)
            goto done;
        heightCount = (int)PyTuple_Size(items);
        def.heights = pyb3_Keep(&cleanup, (size_t)heightCount * sizeof(float));
        int failed  = def.heights ? 0 : -1;
        for (int i = 0; !failed && i < heightCount; ++i)
            failed = jora_Float(PyTuple_GetItem(items, i), &def.heights[i]);
        Py_DECREF(items);
        if (failed)
            goto done;
    }
    if (heightCount != def.countX * def.countZ) {
        PyErr_Format(PyExc_ValueError, "%d x %d heights expected, got %d", def.countX, def.countZ, heightCount);
        goto done;
    }
    float low = def.heights[0], high = def.heights[0];
    for (int i = 1; i < heightCount; ++i) {
        low  = def.heights[i] < low ? def.heights[i] : low;
        high = def.heights[i] > high ? def.heights[i] : high;
    }
    def.globalMinimumHeight = low;
    def.globalMaximumHeight = high;
    if ((given[5] && given[5] != Py_None && jora_Float(given[5], &def.globalMinimumHeight) < 0) ||
        (given[6] && given[6] != Py_None && jora_Float(given[6], &def.globalMaximumHeight) < 0))
        goto done;
    if (given[4] && given[4] != Py_None) {
        if (pyb3_Indices(given[4], (void**)&def.materialIndices, &materialCount, 1, &cleanup) < 0)
            goto done;
        if (materialCount != (def.countX - 1) * (def.countZ - 1)) {
            PyErr_SetString(PyExc_ValueError, "one material index per grid cell (255 is a hole)");
            goto done;
        }
    }
    b3HeightFieldData* field = NULL;
    Py_BEGIN_ALLOW_THREADS
    field = b3CreateHeightField(&def);
    Py_END_ALLOW_THREADS
    result = pyb3_HeightFieldTake(field);
done:
    pyb3_Release(&cleanup);
    return result;
}

// A sequence argument converted item by item into a kept array.
static int pyb3_Items(PyObject* value, size_t size, void** out, int* count, pyb3Cleanup* cleanup, PyObject** items) {
    *items = value && value != Py_None ? PySequence_Tuple(value) : PyTuple_New(0);
    if (!*items)
        return -1;
    *count = (int)PyTuple_Size(*items);
    *out   = pyb3_Keep(cleanup, (size_t)*count * size);
    return *out ? 0 : -1;
}

static int pyb3_MaterialOrDefault(PyObject* value, b3SurfaceMaterial* out, pyb3Cleanup* cleanup) {
    if (!value || value == Py_None) {
        *out = b3DefaultSurfaceMaterial();
        return 0;
    }
    return pyb3_ToSurfaceMaterial(value, out, cleanup);
}

// One item of a compound list: a tuple whose last fields may be left out.
static int pyb3_Part(PyObject* item, Py_ssize_t least, Py_ssize_t most, PyObject** parts) {
    if (!PyTuple_Check(item) || PyTuple_Size(item) < least || PyTuple_Size(item) > most) {
        PyErr_Format(PyExc_TypeError, "a compound part is a tuple of %zd to %zd items", least, most);
        return -1;
    }
    for (Py_ssize_t i = 0; i < most; ++i)
        parts[i] = i < PyTuple_Size(item) ? PyTuple_GetItem(item, i) : NULL;
    return 0;
}

// create_compound(spheres=(), capsules=(), hulls=(), meshes=()) -> Compound
//   spheres: (Sphere, material=None); capsules: (Capsule, material=None);
//   hulls: (Hull, transform, material=None); meshes: (MeshData, transform, scale, materials=None).
// Everything is cloned into the compound.
static PyObject* pyb3_CreateCompound(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"spheres", "capsules", "hulls", "meshes", NULL};
    PyObject*     given[4];
    PyObject*     lists[4]   = {NULL, NULL, NULL, NULL};
    b3CompoundDef def        = {0};
    pyb3Cleanup   cleanup    = {0};
    PyObject*     result     = NULL;
    PyObject*     parts[4];
    if (jora_Arguments("create_compound", args, nargs, kwnames, keywords, 0, given) < 0)
        return NULL;
    if (pyb3_Items(given[0], sizeof(b3CompoundSphereDef), (void**)&def.spheres, &def.sphereCount, &cleanup, &lists[0]) < 0 ||
        pyb3_Items(given[1], sizeof(b3CompoundCapsuleDef), (void**)&def.capsules, &def.capsuleCount, &cleanup, &lists[1]) < 0 ||
        pyb3_Items(given[2], sizeof(b3CompoundHullDef), (void**)&def.hulls, &def.hullCount, &cleanup, &lists[2]) < 0)
        goto done;
    // meshes may carry their own material arrays: one more kept block each, so they come last and
    // are capped by what pyb3Cleanup holds
    if (pyb3_Items(given[3], sizeof(b3CompoundMeshDef), (void**)&def.meshes, &def.meshCount, &cleanup, &lists[3]) < 0)
        goto done;
    for (int i = 0; i < def.sphereCount; ++i)
        if (pyb3_Part(PyTuple_GetItem(lists[0], i), 1, 2, parts) < 0 || pyb3_ToSphere(parts[0], &def.spheres[i].sphere, &cleanup) < 0 ||
            pyb3_MaterialOrDefault(parts[1], &def.spheres[i].material, &cleanup) < 0)
            goto done;
    for (int i = 0; i < def.capsuleCount; ++i)
        if (pyb3_Part(PyTuple_GetItem(lists[1], i), 1, 2, parts) < 0 || pyb3_ToCapsule(parts[0], &def.capsules[i].capsule, &cleanup) < 0 ||
            pyb3_MaterialOrDefault(parts[1], &def.capsules[i].material, &cleanup) < 0)
            goto done;
    for (int i = 0; i < def.hullCount; ++i)
        if (pyb3_Part(PyTuple_GetItem(lists[2], i), 2, 3, parts) < 0 || pyb3_ToHull(parts[0], &def.hulls[i].hull) < 0 ||
            pyb3_ToTransform(parts[1], &def.hulls[i].transform) < 0 ||
            pyb3_MaterialOrDefault(parts[2], &def.hulls[i].material, &cleanup) < 0)
            goto done;
    for (int i = 0; i < def.meshCount; ++i) {
        b3CompoundMeshDef* mesh = &def.meshes[i];
        if (pyb3_Part(PyTuple_GetItem(lists[3], i), 3, 4, parts) < 0 || pyb3_ToMeshData(parts[0], &mesh->meshData) < 0 ||
            pyb3_ToTransform(parts[1], &mesh->transform) < 0 || pyb3_ToVec3(parts[2], &mesh->scale) < 0)
            goto done;
        if (parts[3] && parts[3] != Py_None &&
            pyb3_ToMaterials(parts[3], (b3SurfaceMaterial**)&mesh->materials, &mesh->materialCount, &cleanup) < 0)
            goto done;
    }
    void* compound = NULL;
    Py_BEGIN_ALLOW_THREADS
    compound = b3CreateCompound(&def);
    Py_END_ALLOW_THREADS
    result = pyb3_GeometryTake(pyb3Compound_Type, compound);
done:
    for (int i = 0; i < 4; ++i)
        Py_XDECREF(lists[i]);
    pyb3_Release(&cleanup);
    return result;
}

// query_mesh((mesh_data, scale), bounds, callback(a, b, c, triangle_index) -> continue)
typedef struct {
    PyObject* callable;
    bool      failed;
} pyb3MeshQuery;

static bool pyb3_OnTriangle(b3Vec3 a, b3Vec3 b, b3Vec3 c, int index, void* context) {
    pyb3MeshQuery* query = context;
    if (query->failed)
        return false;
    PyObject* result = PyObject_CallFunction(query->callable, "NNNi", pyb3_FromVec3(a), pyb3_FromVec3(b), pyb3_FromVec3(c), index);
    int       go     = result ? PyObject_IsTrue(result) : -1;
    Py_XDECREF(result);
    if (go < 0) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return false;
    }
    return go != 0;
}

static PyObject* pyb3_QueryMesh(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Mesh mesh;
    b3AABB bounds;
    if (jora_Positional("query_mesh", nargs, 3, 3) < 0 || pyb3_ToMesh(args[0], &mesh) < 0 || pyb3_ToAABB(args[1], &bounds) < 0)
        return NULL;
    pyb3MeshQuery query = {args[2], false};
    b3QueryMesh(&mesh, bounds, pyb3_OnTriangle, &query);
    if (pyb3_Check() < 0)
        return NULL;
    Py_RETURN_NONE;
}

static PyObject* pyb3_QueryHeightField(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    const b3HeightFieldData* field;
    b3AABB                   bounds;
    if (jora_Positional("query_height_field", nargs, 3, 3) < 0 || pyb3_ToHeightField(args[0], &field) < 0 ||
        pyb3_ToAABB(args[1], &bounds) < 0)
        return NULL;
    pyb3MeshQuery query = {args[2], false};
    b3QueryHeightField(field, bounds, pyb3_OnTriangle, &query);
    if (pyb3_Check() < 0)
        return NULL;
    Py_RETURN_NONE;
}

static PyMethodDef pyb3Geometry_Functions[] = {
    {"create_hull",         PYB3_FAST pyb3_CreateHull,        METH_FASTCALL, "create_hull(points, max_vertex_count=64) -> Hull"},
    {"create_mesh",         PYB3_FAST pyb3_CreateMesh,        METH_FASTCALL | METH_KEYWORDS, "create_mesh(vertices, indices, material_indices=None, ...) -> MeshData"},
    {"create_height_field", PYB3_FAST pyb3_CreateHeightField, METH_FASTCALL | METH_KEYWORDS, "create_height_field(heights, count_x, count_z, scale, ...) -> HeightField"},
    {"create_compound",     PYB3_FAST pyb3_CreateCompound,    METH_FASTCALL | METH_KEYWORDS, "create_compound(spheres=(), capsules=(), hulls=(), meshes=()) -> Compound"},
    {"query_mesh",          PYB3_FAST pyb3_QueryMesh,         METH_FASTCALL, "query_mesh((mesh_data, scale), bounds, callback(a, b, c, triangle_index) -> continue)"},
    {"query_height_field",  PYB3_FAST pyb3_QueryHeightField,  METH_FASTCALL, "query_height_field(height_field, bounds, callback(a, b, c, triangle_index) -> continue)"},
    {NULL},
};

static PyType_Spec pyb3Geometry_Specs[4] = {
    {"jora.box3d.Hull",        sizeof(pyb3Geometry), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION, pyb3Hull_Slots},
    {"jora.box3d.MeshData",    sizeof(pyb3Geometry), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION, pyb3MeshData_Slots},
    {"jora.box3d.HeightField", sizeof(pyb3Geometry), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION, pyb3HeightField_Slots},
    {"jora.box3d.Compound",    sizeof(pyb3Geometry), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION, pyb3Compound_Slots},
};

int pyb3Geometry_Define(PyObject* module) {
    PyTypeObject** types[4] = {&pyb3Hull_Type, &pyb3MeshData_Type, &pyb3HeightField_Type, &pyb3Compound_Type};
    const char*    names[4] = {"Hull", "MeshData", "HeightField", "Compound"};
    for (int i = 0; i < 4; ++i) {
        if (!*types[i] && !(*types[i] = (PyTypeObject*)PyType_FromSpec(&pyb3Geometry_Specs[i])))
            return -1;
        if (PyModule_AddObjectRef(module, names[i], (PyObject*)*types[i]) < 0)
            return -1;
    }
    return PyModule_AddFunctions(module, pyb3Geometry_Functions);
}
