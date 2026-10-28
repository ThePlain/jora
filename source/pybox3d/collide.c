#include <gen.h>

// Narrow phase without a world: manifolds between two shapes, the distance between two proxies,
// the character mover's plane solver.

#define PYB3_FAST (PyCFunction)(void (*)(void))

enum { PYB3_MANIFOLD_POINTS = 16 };

// The manifold Box3D filled in `points`, as a LocalManifold record.
static PyObject* pyb3_Manifold(b3LocalManifold* manifold) {
    return pyb3_FromLocalManifold(manifold);
}

static void pyb3_Begin(b3LocalManifold* manifold, b3LocalManifoldPoint* points) {
    memset(manifold, 0, sizeof(*manifold));
    manifold->points = points;
}

// Two geometries of the given kinds; 's' sphere, 'c' capsule, 'h' hull.
static int pyb3_Geometry(char kind, PyObject* value, void* out, pyb3Cleanup* cleanup) {
    switch (kind) {
        case 's': return pyb3_ToSphere(value, out, cleanup);
        case 'c': return pyb3_ToCapsule(value, out, cleanup);
        default:  return pyb3_ToHull(value, out);
    }
}

#define PYB3_COLLIDE_PAIR(Name, Label, KA, TA, KB, TB, Call)                                              \
    static PyObject* Name(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {                   \
        TA                   a;                                                                           \
        TB                   b;                                                                           \
        b3Transform          transform;                                                                   \
        pyb3Cleanup          cleanup = {0};                                                               \
        b3LocalManifold      manifold;                                                                    \
        b3LocalManifoldPoint points[PYB3_MANIFOLD_POINTS];                                                \
        if (jora_Positional(Label, nargs, 3, 3) < 0 || pyb3_Geometry(KA, args[0], &a, &cleanup) < 0 ||    \
            pyb3_Geometry(KB, args[1], &b, &cleanup) < 0 || pyb3_ToTransform(args[2], &transform) < 0)    \
            return NULL;                                                                                  \
        pyb3_Begin(&manifold, points);                                                                    \
        Call;                                                                                             \
        return pyb3_Manifold(&manifold);                                                                  \
    }

PYB3_COLLIDE_PAIR(pyb3_CollideSpheres, "collide_spheres", 's', b3Sphere, 's', b3Sphere,
                  b3CollideSpheres(&manifold, PYB3_MANIFOLD_POINTS, &a, &b, transform))
PYB3_COLLIDE_PAIR(pyb3_CollideCapsuleAndSphere, "collide_capsule_and_sphere", 'c', b3Capsule, 's', b3Sphere,
                  b3CollideCapsuleAndSphere(&manifold, PYB3_MANIFOLD_POINTS, &a, &b, transform))
PYB3_COLLIDE_PAIR(pyb3_CollideCapsules, "collide_capsules", 'c', b3Capsule, 'c', b3Capsule,
                  b3CollideCapsules(&manifold, PYB3_MANIFOLD_POINTS, &a, &b, transform))
PYB3_COLLIDE_PAIR(pyb3_CollideHullAndSphere, "collide_hull_and_sphere", 'h', const b3HullData*, 's', b3Sphere,
                  b3SimplexCache cache = {0}; b3CollideHullAndSphere(&manifold, PYB3_MANIFOLD_POINTS, a, &b, transform, &cache))
PYB3_COLLIDE_PAIR(pyb3_CollideHullAndCapsule, "collide_hull_and_capsule", 'h', const b3HullData*, 'c', b3Capsule,
                  b3SimplexCache cache = {0}; b3CollideHullAndCapsule(&manifold, PYB3_MANIFOLD_POINTS, a, &b, transform, &cache))
PYB3_COLLIDE_PAIR(pyb3_CollideHulls, "collide_hulls", 'h', const b3HullData*, 'h', const b3HullData*,
                  b3SATCache cache = {0}; b3CollideHulls(&manifold, PYB3_MANIFOLD_POINTS, a, b, transform, &cache))

// A triangle as three points.
static int pyb3_Triangle(PyObject* value, b3Vec3* out) {
    if (pyb3_Fields(value, 3, "a triangle (three points)") < 0)
        return -1;
    for (int i = 0; i < 3; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = pyb3_ToVec3(item, &out[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    return 0;
}

// collide_sphere_and_triangle(sphere, triangle) and collide_capsule_and_triangle(capsule, triangle)
static PyObject* pyb3_CollideSphereAndTriangle(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Sphere             sphere;
    b3Vec3               triangle[3];
    pyb3Cleanup          cleanup = {0};
    b3LocalManifold      manifold;
    b3LocalManifoldPoint points[PYB3_MANIFOLD_POINTS];
    if (jora_Positional("collide_sphere_and_triangle", nargs, 2, 2) < 0 || pyb3_ToSphere(args[0], &sphere, &cleanup) < 0 ||
        pyb3_Triangle(args[1], triangle) < 0)
        return NULL;
    pyb3_Begin(&manifold, points);
    b3CollideSphereAndTriangle(&manifold, PYB3_MANIFOLD_POINTS, &sphere, triangle);
    return pyb3_Manifold(&manifold);
}

static PyObject* pyb3_CollideCapsuleAndTriangle(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Capsule            capsule;
    b3Vec3               triangle[3];
    pyb3Cleanup          cleanup = {0};
    b3LocalManifold      manifold;
    b3LocalManifoldPoint points[PYB3_MANIFOLD_POINTS];
    b3SimplexCache       cache = {0};
    if (jora_Positional("collide_capsule_and_triangle", nargs, 2, 2) < 0 || pyb3_ToCapsule(args[0], &capsule, &cleanup) < 0 ||
        pyb3_Triangle(args[1], triangle) < 0)
        return NULL;
    pyb3_Begin(&manifold, points);
    b3CollideCapsuleAndTriangle(&manifold, PYB3_MANIFOLD_POINTS, &capsule, triangle, &cache);
    return pyb3_Manifold(&manifold);
}

// collide_hull_and_triangle(hull, triangle, triangle_flags=0)
static PyObject* pyb3_CollideHullAndTriangle(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    const b3HullData*    hull;
    b3Vec3               triangle[3];
    int                  flags = 0;
    b3LocalManifold      manifold;
    b3LocalManifoldPoint points[PYB3_MANIFOLD_POINTS];
    b3SATCache           cache = {0};
    if (jora_Positional("collide_hull_and_triangle", nargs, 2, 3) < 0 || pyb3_ToHull(args[0], &hull) < 0 ||
        pyb3_Triangle(args[1], triangle) < 0 || (nargs > 2 && jora_Int(args[2], &flags) < 0))
        return NULL;
    pyb3_Begin(&manifold, points);
    b3CollideHullAndTriangle(&manifold, PYB3_MANIFOLD_POINTS, hull, triangle[0], triangle[1], triangle[2], flags, &cache);
    return pyb3_Manifold(&manifold);
}

// shape_distance(input: DistanceInput) -> DistanceOutput
static PyObject* pyb3_ShapeDistance(PyObject* module, PyObject* argument) {
    b3DistanceInput input;
    b3SimplexCache  cache   = {0};
    pyb3Cleanup     cleanup = {0};
    PyObject*       result  = NULL;
    if (pyb3_ToDistanceInput(argument, &input, &cleanup) == 0) {
        b3DistanceOutput output = b3ShapeDistance(&input, &cache, NULL, 0);
        result                  = pyb3_FromDistanceOutput(&output);
    }
    pyb3_Release(&cleanup);
    return result;
}

static int pyb3_Planes(PyObject* value, b3CollisionPlane** out, int* count, pyb3Cleanup* cleanup) {
    PyObject* items = PySequence_Tuple(value);
    if (!items)
        return -1;
    *count     = (int)PyTuple_Size(items);
    *out       = pyb3_Keep(cleanup, (size_t)*count * sizeof(b3CollisionPlane));
    int failed = *out ? 0 : -1;
    for (int i = 0; !failed && i < *count; ++i)
        failed = pyb3_ToCollisionPlane(PyTuple_GetItem(items, i), &(*out)[i], cleanup);
    Py_DECREF(items);
    return failed;
}

// solve_planes(target_delta, planes) -> (PlaneSolverResult, planes with their push solved)
static PyObject* pyb3_SolvePlanes(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Vec3            delta;
    b3CollisionPlane* planes  = NULL;
    int               count   = 0;
    pyb3Cleanup       cleanup = {0};
    PyObject*         result  = NULL;
    if (jora_Positional("solve_planes", nargs, 2, 2) == 0 && pyb3_ToVec3(args[0], &delta) == 0 &&
        pyb3_Planes(args[1], &planes, &count, &cleanup) == 0) {
        b3PlaneSolverResult solved = b3SolvePlanes(delta, planes, count);
        PyObject*           tuple  = PyTuple_New(count);
        for (int i = 0; tuple && i < count; ++i) {
            PyObject* plane = pyb3_FromCollisionPlane(&planes[i]);
            if (!plane)
                Py_CLEAR(tuple);
            else
                PyTuple_SetItem(tuple, i, plane);
        }
        result = tuple ? Py_BuildValue("(NN)", pyb3_FromPlaneSolverResult(&solved), tuple) : NULL;
    }
    pyb3_Release(&cleanup);
    return result;
}

// clip_vector(vector, planes) -> f32vec3
static PyObject* pyb3_ClipVector(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    b3Vec3            vector;
    b3CollisionPlane* planes  = NULL;
    int               count   = 0;
    pyb3Cleanup       cleanup = {0};
    PyObject*         result  = NULL;
    if (jora_Positional("clip_vector", nargs, 2, 2) == 0 && pyb3_ToVec3(args[0], &vector) == 0 &&
        pyb3_Planes(args[1], &planes, &count, &cleanup) == 0)
        result = pyb3_FromVec3(b3ClipVector(vector, planes, count));
    pyb3_Release(&cleanup);
    return result;
}

static PyMethodDef pyb3Collide_Functions[] = {
    {"collide_spheres",              PYB3_FAST pyb3_CollideSpheres,            METH_FASTCALL, "collide_spheres(sphere_a, sphere_b, transform_b_to_a) -> LocalManifold"},
    {"collide_capsule_and_sphere",   PYB3_FAST pyb3_CollideCapsuleAndSphere,   METH_FASTCALL, "collide_capsule_and_sphere(capsule_a, sphere_b, transform_b_to_a) -> LocalManifold"},
    {"collide_capsules",             PYB3_FAST pyb3_CollideCapsules,           METH_FASTCALL, "collide_capsules(capsule_a, capsule_b, transform_b_to_a) -> LocalManifold"},
    {"collide_hull_and_sphere",      PYB3_FAST pyb3_CollideHullAndSphere,      METH_FASTCALL, "collide_hull_and_sphere(hull_a, sphere_b, transform_b_to_a) -> LocalManifold"},
    {"collide_hull_and_capsule",     PYB3_FAST pyb3_CollideHullAndCapsule,     METH_FASTCALL, "collide_hull_and_capsule(hull_a, capsule_b, transform_b_to_a) -> LocalManifold"},
    {"collide_hulls",                PYB3_FAST pyb3_CollideHulls,              METH_FASTCALL, "collide_hulls(hull_a, hull_b, transform_b_to_a) -> LocalManifold"},
    {"collide_sphere_and_triangle",  PYB3_FAST pyb3_CollideSphereAndTriangle,  METH_FASTCALL, "collide_sphere_and_triangle(sphere, triangle) -> LocalManifold"},
    {"collide_capsule_and_triangle", PYB3_FAST pyb3_CollideCapsuleAndTriangle, METH_FASTCALL, "collide_capsule_and_triangle(capsule, triangle) -> LocalManifold"},
    {"collide_hull_and_triangle",    PYB3_FAST pyb3_CollideHullAndTriangle,    METH_FASTCALL, "collide_hull_and_triangle(hull, triangle, triangle_flags=0) -> LocalManifold"},
    {"shape_distance",               pyb3_ShapeDistance,                       METH_O,        "shape_distance(input: DistanceInput) -> DistanceOutput"},
    {"solve_planes",                 PYB3_FAST pyb3_SolvePlanes,               METH_FASTCALL, "solve_planes(target_delta, planes) -> (PlaneSolverResult, planes)"},
    {"clip_vector",                  PYB3_FAST pyb3_ClipVector,                METH_FASTCALL, "clip_vector(vector, planes) -> f32vec3"},
    {NULL},
};

int pyb3Collide_Define(PyObject* module) {
    return PyModule_AddFunctions(module, pyb3Collide_Functions);
}
