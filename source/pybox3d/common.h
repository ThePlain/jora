#ifndef JORA_PYBOX3D_COMMON_H
#define JORA_PYBOX3D_COMMON_H

#include <args.h>
#include <jora_math.h>

// jora.box3d follows Box3D 0.1's API. World, Body, Shape and Joint (one subtype per joint kind) are
// one object per id: the object sits in the id's user data and lives while the id does, owned by its
// world; destroying a body takes its shapes and joints, destroying the world takes everything, and a
// dead object raises RuntimeError. Factories are module functions (create_world, create_body, ...).
//
// Box3D reports nothing but its asserts (off in release builds): ids are checked here before every
// call. Callbacks can run on Box3D's worker threads during World.step; they take the GIL, and an
// exception one raises is raised by the call that ran it (step, a query).

extern const joraMathAPI* pyb3_Math;

// Memory a conversion allocated for the length of one call.
typedef struct {
    void* blocks[64];
    int   count;
} pyb3Cleanup;

void* pyb3_Keep(pyb3Cleanup* cleanup, size_t bytes);
void  pyb3_Release(pyb3Cleanup* cleanup);

int  pyb3_Check(void);
void pyb3_Defer(PyObject* callable);

// entities -------------------------------------------------------------------------------------

typedef struct pyb3World pyb3World;

enum { PYB3_BODY, PYB3_SHAPE, PYB3_JOINT };

typedef struct pyb3Entity {
    PyObject_HEAD

    pyb3World*         world;      // borrowed; NULL once the id is gone
    struct pyb3Entity* prev;       // the world's entities: it owns one reference to each
    struct pyb3Entity* next;
    PyObject*          data;       // the caller's
    PyObject*          keep;       // what Box3D references and must outlive the shape (mesh, height field, compound)
    int                kind;
    union {
        b3BodyId  body;
        b3ShapeId shape;
        b3JointId joint;
    } id;
} pyb3Entity;

enum { PYB3_CUSTOM_FILTER, PYB3_PRE_SOLVE, PYB3_FRICTION, PYB3_RESTITUTION, PYB3_WORLD_CALLBACKS };

struct pyb3World {
    PyObject_HEAD

    b3WorldId   id;
    bool        alive;
    pyb3Entity* entities;
    PyObject*   data;
    PyObject*   callbacks[PYB3_WORLD_CALLBACKS];
};

extern PyTypeObject* pyb3World_Type;
extern PyTypeObject* pyb3Body_Type;
extern PyTypeObject* pyb3Shape_Type;
extern PyTypeObject* pyb3Joint_Type;
extern PyTypeObject* pyb3JointKinds[9];        // by b3JointType
extern PyTypeObject* pyb3Contact_Type;
extern PyTypeObject* pyb3Hull_Type;
extern PyTypeObject* pyb3MeshData_Type;
extern PyTypeObject* pyb3HeightField_Type;
extern PyTypeObject* pyb3Compound_Type;
extern PyTypeObject* pyb3DynamicTree_Type;

pyb3Entity* pyb3_Adopt(pyb3World* world, PyTypeObject* type, int kind);
void        pyb3_Forget(pyb3Entity* entity);
void        pyb3_ForgetBody(b3BodyId id);

int pyb3_WorldId(PyObject* self, b3WorldId* id);
int pyb3_BodyId(PyObject* self, b3BodyId* id);
int pyb3_ShapeId(PyObject* self, b3ShapeId* id);
int pyb3_JointId(PyObject* self, b3JointId* id);

// geometry objects own Box3D's data
typedef struct {
    PyObject_HEAD

    void* data;
} pyb3Geometry;

// conversions ----------------------------------------------------------------------------------

int pyb3_Fields(PyObject* value, Py_ssize_t count, const char* what);

int pyb3_ToFloat(PyObject* value, float* out);
int pyb3_ToDouble(PyObject* value, double* out);
int pyb3_ToBool(PyObject* value, bool* out);
int pyb3_ToInt(PyObject* value, int* out);
int pyb3_ToInt32(PyObject* value, int32_t* out);
int pyb3_ToU32(PyObject* value, uint32_t* out);
int pyb3_ToU64(PyObject* value, uint64_t* out);
int pyb3_ToBodyType(PyObject* value, b3BodyType* out);
int pyb3_ToVec3(PyObject* value, b3Vec3* out);
int pyb3_ToQuat(PyObject* value, b3Quat* out);
int pyb3_ToTransform(PyObject* value, b3Transform* out);
int pyb3_ToAABB(PyObject* value, b3AABB* out);
int pyb3_ToMatrix3(PyObject* value, b3Matrix3* out);
int pyb3_ToPlane(PyObject* value, b3Plane* out);
int pyb3_ToString(PyObject* value, const char** out);
int pyb3_ToBodyId(PyObject* value, b3BodyId* out);
int pyb3_ToShapeId(PyObject* value, b3ShapeId* out);
int pyb3_ToJointId(PyObject* value, b3JointId* out);
int pyb3_ToContactId(PyObject* value, b3ContactId* out);
int pyb3_ToHull(PyObject* value, const b3HullData** out);
int pyb3_ToMeshData(PyObject* value, const b3MeshData** out);
int pyb3_ToHeightField(PyObject* value, const b3HeightFieldData** out);
int pyb3_ToCompound(PyObject* value, const b3CompoundData** out);
int pyb3_ToMesh(PyObject* value, b3Mesh* out);
int pyb3_ToProxy(PyObject* value, b3ShapeProxy* out, pyb3Cleanup* cleanup);
int pyb3_ToPoints(PyObject* value, b3Vec3** out, int* count, pyb3Cleanup* cleanup);
int pyb3_ToMaterials(PyObject* value, b3SurfaceMaterial** out, int* count, pyb3Cleanup* cleanup);
int pyb3_ToFilterOrDefault(PyObject* value, b3QueryFilter* out);

PyObject* pyb3_FromVec3(b3Vec3 value);
PyObject* pyb3_FromQuat(b3Quat value);
PyObject* pyb3_FromTransform(b3Transform value);
PyObject* pyb3_FromAABB(b3AABB value);
PyObject* pyb3_FromMatrix3(b3Matrix3 value);
PyObject* pyb3_FromPlane(b3Plane value);
PyObject* pyb3_FromString(const char* value);
PyObject* pyb3_FromProxy(const b3ShapeProxy* value);
PyObject* pyb3_FromWorld(b3WorldId id);
PyObject* pyb3_FromBody(b3BodyId id);
PyObject* pyb3_FromShape(b3ShapeId id);
PyObject* pyb3_FromJoint(b3JointId id);
PyObject* pyb3_FromContact(b3ContactId id);
PyObject* pyb3_HullTake(b3HullData* hull);
PyObject* pyb3_HullFromBox(const b3BoxHull* box);
PyObject* pyb3_MeshTake(b3MeshData* mesh);
PyObject* pyb3_HeightFieldTake(b3HeightFieldData* heightField);
PyObject* pyb3_GeometryTake(PyTypeObject* type, void* data);

PyMethodDef* pyb3_Methods(PyMethodDef* a, PyMethodDef* b);
PyGetSetDef* pyb3_GetSets(PyGetSetDef* a, PyGetSetDef* b);

int pyb3World_Define(PyObject* module);
int pyb3Body_Define(PyObject* module);
int pyb3Shape_Define(PyObject* module);
int pyb3Joint_Define(PyObject* module);
int pyb3Contact_Define(PyObject* module);
int pyb3Geometry_Define(PyObject* module);
int pyb3Tree_Define(PyObject* module);
int pyb3Collide_Define(PyObject* module);

#endif
