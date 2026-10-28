"""Generates the regular part of jora.box3d from Box3D's headers.

    python tools/gen_box3d.py

Writes source/pybox3d/gen_*.{c,h} and source/pybox3d/gen_stub.pyi:
- methods and properties of World, Body, Shape, Joint and the joint kinds, from b3<Class>_<Name> functions
  (Get/Set pairs and Is/Enable pairs become properties, the rest methods, out-pointers come back as tuples);
- a record type (struct sequence) per struct the API passes, with converters both ways;
- keyword parsers for the definitions (b3BodyDef, ...), the joint base flattened;
- module functions for the free functions of collision.h whose types it knows;
- the constants (enums and integer B3_* defines).
What it cannot express is listed in HANDWRITTEN and done by hand in the other source files; anything
else it cannot express stops it, so a new Box3D function is never silently left out.
"""

from __future__ import annotations

import os
import re
import sys
from dataclasses import dataclass, field

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
INCLUDE = os.path.join(ROOT, "extern", "box3d", "include", "box3d")
OUT = os.path.join(ROOT, "source", "pybox3d")

# parsing ----------------------------------------------------------------------------------------


def strip(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


@dataclass
class Param:
    type: str
    name: str


@dataclass
class Function:
    ret: str
    name: str
    params: list[Param]
    header: str


@dataclass
class Field:
    type: str
    name: str
    count: str | None = None          # fixed array length


def parse_functions(header: str) -> list[Function]:
    text = strip(open(os.path.join(INCLUDE, header), encoding="utf-8").read())
    result = []
    for m in re.finditer(r"B3_API\s+([^;{]+?)\s*\(([^;{]*?)\)\s*;", text, re.S):
        head, args = " ".join(m.group(1).split()), " ".join(m.group(2).split())
        ret, name = head.rsplit(" ", 1)
        while name.startswith("*"):
            ret += "*"
            name = name[1:]
        params = []
        if args and args != "void":
            for a in args.split(","):
                a = a.strip().replace(" *", "* ").replace("  ", " ")
                t, n = a.rsplit(" ", 1)
                while n.startswith("*"):
                    t += "*"
                    n = n[1:]
                params.append(Param(t.replace(" *", "*"), n))
        result.append(Function(ret.replace(" *", "*"), name, params, header))
    return result


def parse_structs() -> tuple[dict[str, list[Field]], dict[str, list[tuple[str, str]]]]:
    structs: dict[str, list[Field]] = {}
    enums: dict[str, list[tuple[str, str]]] = {}
    for header in ("types.h", "collision.h", "math_functions.h", "id.h", "base.h"):
        text = strip(open(os.path.join(INCLUDE, header), encoding="utf-8").read())
        for m in re.finditer(r"typedef\s+struct\s+(\w+)\s*\{(.*?)\}\s*(\w+)\s*;", text, re.S):
            body = m.group(2)
            if "union" in body or "(" in body:
                structs[m.group(3)] = []             # not expressible: never used as a record
                continue
            fields = []
            for decl in body.split(";"):
                decl = " ".join(decl.split()).replace("struct ", "")
                if not decl:
                    continue
                arr = re.match(r"(.*\S)\s+(\w+)\s*\[\s*(\w+)\s*\]$", decl)
                if arr:
                    fields.append(Field(arr.group(1), arr.group(2), arr.group(3)))
                    continue
                first, *more = [x.strip() for x in decl.split(",")]
                t, n = re.match(r"(.*[\s*])(\w+)$", first).groups()
                t = " ".join(t.split()).replace(" *", "*")
                fields.append(Field(t, n))
                for n in more:
                    fields.append(Field(t.rstrip("*"), n))
            structs[m.group(3)] = fields
        for m in re.finditer(r"typedef\s+enum\s+(\w+)\s*\{(.*?)\}\s*(\w+)\s*;", text, re.S):
            items = []
            for item in m.group(2).split(","):
                item = item.strip()
                if not item:
                    continue
                name = item.split("=")[0].strip()
                items.append((name, name))
            enums[m.group(3)] = items
    return structs, enums


def snake(name: str) -> str:
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", s)
    return s.lower()


# types ------------------------------------------------------------------------------------------
#
# Every C type the generated code passes: how a value goes to Python (an expression giving a new
# reference, NULL on error), how it comes from Python (a function filling a C lvalue, -1 on error)
# and its name in the stub.


@dataclass
class Type:
    c: str                            # the C type of a local
    to_py: str | None                 # format with {v}: a value of type c
    from_py: str | None               # name of int f(PyObject*, c*)
    pyi: str
    cleanup: bool = False             # from_py takes a pyb3Cleanup* as its third argument


TYPES: dict[str, Type] = {
    "float":            Type("float", "PyFloat_FromDouble({v})", "pyb3_ToFloat", "float"),
    "double":           Type("double", "PyFloat_FromDouble({v})", "pyb3_ToDouble", "float"),
    "bool":             Type("bool", "PyBool_FromLong({v})", "pyb3_ToBool", "bool"),
    "int":              Type("int", "PyLong_FromLong({v})", "pyb3_ToInt", "int"),
    "int32_t":          Type("int32_t", "PyLong_FromLong({v})", "pyb3_ToInt32", "int"),
    "uint8_t":          Type("uint8_t", "PyLong_FromLong({v})", None, "int"),
    "uint16_t":         Type("uint16_t", "PyLong_FromLong({v})", None, "int"),
    "uint32_t":         Type("uint32_t", "PyLong_FromUnsignedLong({v})", "pyb3_ToU32", "int"),
    "uint64_t":         Type("uint64_t", "PyLong_FromUnsignedLongLong({v})", "pyb3_ToU64", "int"),
    "size_t":           Type("size_t", "PyLong_FromSize_t({v})", None, "int"),
    "b3Vec3":           Type("b3Vec3", "pyb3_FromVec3({v})", "pyb3_ToVec3", "f32vec3"),
    "b3Pos":            Type("b3Pos", "pyb3_FromVec3({v})", "pyb3_ToVec3", "f32vec3"),
    "b3Quat":           Type("b3Quat", "pyb3_FromQuat({v})", "pyb3_ToQuat", "f32quat"),
    "b3Transform":      Type("b3Transform", "pyb3_FromTransform({v})", "pyb3_ToTransform", "Transform"),
    "b3WorldTransform": Type("b3WorldTransform", "pyb3_FromTransform({v})", "pyb3_ToTransform", "Transform"),
    "b3AABB":           Type("b3AABB", "pyb3_FromAABB({v})", "pyb3_ToAABB", "AABB"),
    "b3Matrix3":        Type("b3Matrix3", "pyb3_FromMatrix3({v})", "pyb3_ToMatrix3", "Matrix3"),
    "b3Plane":          Type("b3Plane", "pyb3_FromPlane({v})", "pyb3_ToPlane", "Plane"),
    "b3WorldId":        Type("b3WorldId", "pyb3_FromWorld({v})", None, "World"),
    "b3BodyId":         Type("b3BodyId", "pyb3_FromBody({v})", "pyb3_ToBodyId", "Body | None"),
    "b3ShapeId":        Type("b3ShapeId", "pyb3_FromShape({v})", "pyb3_ToShapeId", "Shape | None"),
    "b3JointId":        Type("b3JointId", "pyb3_FromJoint({v})", "pyb3_ToJointId", "Joint | None"),
    "b3ContactId":      Type("b3ContactId", "pyb3_FromContact({v})", "pyb3_ToContactId", "Contact"),
    "b3BodyType":       Type("b3BodyType", "PyLong_FromLong((long){v})", "pyb3_ToBodyType", "int"),
    "b3ShapeType":      Type("b3ShapeType", "PyLong_FromLong((long){v})", None, "int"),
    "b3JointType":      Type("b3JointType", "PyLong_FromLong((long){v})", None, "int"),
    "b3TOIState":       Type("b3TOIState", "PyLong_FromLong((long){v})", None, "int"),
    "b3TriangleFeature": Type("b3TriangleFeature", "PyLong_FromLong((long){v})", None, "int"),
    "const char*":      Type("const char*", "pyb3_FromString({v})", "pyb3_ToString", "str"),
    "b3HullData*":      Type("b3HullData*", "pyb3_HullTake({v})", None, "Hull"),
    "const b3HullData*": Type("const b3HullData*", None, "pyb3_ToHull", "Hull"),
    "b3BoxHull":        Type("b3BoxHull", "pyb3_HullFromBox(&{v})", None, "Hull"),
    "b3MeshData*":      Type("b3MeshData*", "pyb3_MeshTake({v})", None, "MeshData"),
    "const b3MeshData*": Type("const b3MeshData*", None, "pyb3_ToMeshData", "MeshData"),
    "b3HeightFieldData*": Type("b3HeightFieldData*", "pyb3_HeightFieldTake({v})", None, "HeightField"),
    "const b3HeightFieldData*": Type("const b3HeightFieldData*", None, "pyb3_ToHeightField", "HeightField"),
    "const b3CompoundData*": Type("const b3CompoundData*", None, "pyb3_ToCompound", "Compound"),
    "const b3Mesh*":    Type("b3Mesh", None, "pyb3_ToMesh", "tuple[MeshData, f32vec3]"),
    "b3ShapeProxy":     Type("b3ShapeProxy", "pyb3_FromProxy(&{v})", "pyb3_ToProxy", "Proxy", cleanup=True),
    "const b3ShapeProxy*": Type("b3ShapeProxy", None, "pyb3_ToProxy", "Proxy", cleanup=True),
}

# What a parameter of a given out-type accepts (the stub's input aliases, defined in box3d.pyi.in)
INPUT_PYI = {
    "f32vec3": "_Vec3", "f32quat": "_Quat", "Transform": "_Transform", "AABB": "_AABB", "Matrix3": "_Matrix3",
    "Plane": "_Plane", "Proxy": "_Proxy", "Body | None": "Body", "Shape | None": "Shape", "Joint | None": "Joint",
    "str": "str | None",
}

# struct types become records: name in Python, and whether a record may be passed in
RECORDS: dict[str, str] = {}          # C struct -> Python record name, filled from the API's needs
RECORD_INPUT: dict[str, bool] = {}

SKIP_FIELDS = {"internalValue", "padding", "version", "userData", "userTaskContext", "userDebugShapeContext"}
RENAME_FIELDS = {"bodyIdA": "body_a", "bodyIdB": "body_b", "shapeIdA": "shape_a", "shapeIdB": "shape_b",
                 "sensorShapeId": "sensor", "visitorShapeId": "visitor", "contactId": "contact", "bodyId": "body",
                 "jointId": "joint", "shapeId": "shape"}

# Functions done by hand (or left out on purpose, with the reason). Everything else must generate.
HANDWRITTEN = {
    # lifetime, ids, identity
    "b3CreateWorld", "b3DestroyWorld", "b3World_IsValid", "b3CreateBody", "b3DestroyBody", "b3Body_IsValid",
    "b3DestroyShape", "b3Shape_IsValid", "b3DestroyJoint", "b3Joint_IsValid", "b3Contact_IsValid",
    "b3World_SetUserData", "b3World_GetUserData", "b3Body_SetUserData", "b3Body_GetUserData",
    "b3Shape_SetUserData", "b3Shape_GetUserData", "b3Joint_SetUserData", "b3Joint_GetUserData",
    "b3CreateSphereShape", "b3CreateCapsuleShape", "b3CreateHullShape", "b3CreateTransformedHullShape",
    "b3CreateMeshShape", "b3CreateHeightFieldShape", "b3CreateCompoundShape",
    "b3CreateParallelJoint", "b3CreateDistanceJoint", "b3CreateMotorJoint", "b3CreateFilterJoint",
    "b3CreatePrismaticJoint", "b3CreateRevoluteJoint", "b3CreateSphericalJoint", "b3CreateWeldJoint",
    "b3CreateWheelJoint",
    # the step, its events and callbacks
    "b3World_Step", "b3World_GetBodyEvents", "b3World_GetSensorEvents", "b3World_GetContactEvents",
    "b3World_GetJointEvents", "b3World_SetCustomFilterCallback", "b3World_SetPreSolveCallback",
    "b3World_SetFrictionCallback", "b3World_SetRestitutionCallback", "b3World_Explode",
    # queries with callbacks or result arrays
    "b3World_OverlapAABB", "b3World_OverlapShape", "b3World_CastRay", "b3World_CastRayClosest",
    "b3World_CastShape", "b3World_CastMover", "b3World_CollideMover",
    "b3Body_GetShapes", "b3Body_GetShapeCount", "b3Body_GetJoints", "b3Body_GetJointCount",
    "b3Body_GetContactCapacity", "b3Body_GetContactData", "b3Body_CastRay", "b3Body_CastShape",
    "b3Body_OverlapShape", "b3Body_CollideMover",
    "b3Shape_GetContactCapacity", "b3Shape_GetContactData", "b3Shape_GetSensorCapacity",
    "b3Shape_GetSensorData", "b3Shape_GetHull", "b3Shape_GetMesh", "b3Shape_GetHeightField",
    "b3Shape_SetMesh", "b3Contact_GetData",
    # geometry from buffers, trees, low-level collision
    "b3CreateHull", "b3CreateMesh", "b3CreateHeightField", "b3CreateCompound", "b3DestroyHull",
    "b3DestroyMesh", "b3DestroyHeightField", "b3DestroyCompound", "b3QueryMesh", "b3QueryHeightField",
    "b3ShapeDistance", "b3SolvePlanes", "b3ClipVector",
    "b3CollideSpheres", "b3CollideCapsuleAndSphere", "b3CollideHullAndSphere", "b3CollideCapsules",
    "b3CollideHullAndCapsule", "b3CollideHulls", "b3CollideCapsuleAndTriangle", "b3CollideHullAndTriangle",
    "b3CollideSphereAndTriangle",
}

LEFT_OUT = {
    # debug draw: a renderer's job (jora.gl draws what the events and queries give)
    "b3World_Draw": "debug draw",
    # diagnostics printed to stdout
    "b3World_DumpMemoryStats": "stdout dump", "b3World_DumpShapeBounds": "stdout dump",
    "b3World_DumpAwake": "stdout dump", "b3World_Dump": "stdout dump",
    # recording and replay: not asked for
    **{n: "recording" for n in (
        "b3CreateRecording", "b3DestroyRecording", "b3Recording_GetData", "b3Recording_GetSize",
        "b3World_StartRecording", "b3World_StopRecording", "b3SaveRecordingToFile", "b3LoadRecordingFromFile",
        "b3ValidateReplay")},
    # the dynamic tree is wrapped by hand as DynamicTree (tree.c)
    **{n: "DynamicTree" for n in (
        "b3DynamicTree_Create", "b3DynamicTree_Destroy", "b3DynamicTree_CreateProxy", "b3DynamicTree_DestroyProxy",
        "b3DynamicTree_MoveProxy", "b3DynamicTree_EnlargeProxy", "b3DynamicTree_SetCategoryBits",
        "b3DynamicTree_GetCategoryBits", "b3DynamicTree_Query", "b3DynamicTree_QueryClosest",
        "b3DynamicTree_RayCast", "b3DynamicTree_BoxCast", "b3DynamicTree_Validate", "b3DynamicTree_GetHeight",
        "b3DynamicTree_GetAreaRatio", "b3DynamicTree_GetRootBounds", "b3DynamicTree_GetProxyCount",
        "b3DynamicTree_Rebuild", "b3DynamicTree_GetByteCount", "b3DynamicTree_ValidateNoEnlarged",
        "b3DynamicTree_Save", "b3DynamicTree_Load")},
    # compound introspection and serialization: unions and raw bytes
    **{n: "compound internals" for n in (
        "b3GetCompoundChild", "b3QueryCompound", "b3GetCompoundCapsule", "b3GetCompoundHull", "b3GetCompoundMesh",
        "b3GetCompoundSphere", "b3GetCompoundMaterials", "b3ConvertCompoundToBytes", "b3ConvertBytesToCompound")},
    # in/out pointers to edit a box in place; b3MakeScaledBoxHull covers it
    "b3ScaleBox": "in-place box edit",
    "b3DumpHeightData": "file dump",
}

# Python names that read better than the mechanical ones
METHOD_RENAMES = {
    ("Body", "Enable"): None, ("Body", "Disable"): None,     # folded into the enabled property
}

# Trailing parameters with a default in Python
DEFAULTS = {"wake": "true", "wakeAttached": "true", "updateBodyMass": "true"}

CLASSES = [
    # Python class, C prefix, id type, id getter
    ("World", "b3World_", "b3WorldId", "pyb3_WorldId"),
    ("Body", "b3Body_", "b3BodyId", "pyb3_BodyId"),
    ("Shape", "b3Shape_", "b3ShapeId", "pyb3_ShapeId"),
    ("Joint", "b3Joint_", "b3JointId", "pyb3_JointId"),
    ("ParallelJoint", "b3ParallelJoint_", "b3JointId", "pyb3_JointId"),
    ("DistanceJoint", "b3DistanceJoint_", "b3JointId", "pyb3_JointId"),
    ("MotorJoint", "b3MotorJoint_", "b3JointId", "pyb3_JointId"),
    ("PrismaticJoint", "b3PrismaticJoint_", "b3JointId", "pyb3_JointId"),
    ("RevoluteJoint", "b3RevoluteJoint_", "b3JointId", "pyb3_JointId"),
    ("SphericalJoint", "b3SphericalJoint_", "b3JointId", "pyb3_JointId"),
    ("WeldJoint", "b3WeldJoint_", "b3JointId", "pyb3_JointId"),
    ("WheelJoint", "b3WheelJoint_", "b3JointId", "pyb3_JointId"),
]

DEFS = {
    # def struct -> (parser name, defaults function)
    "b3WorldDef": "b3DefaultWorldDef",
    "b3BodyDef": "b3DefaultBodyDef",
    "b3ShapeDef": "b3DefaultShapeDef",
    "b3ExplosionDef": "b3DefaultExplosionDef",
    "b3DistanceJointDef": "b3DefaultDistanceJointDef",
    "b3MotorJointDef": "b3DefaultMotorJointDef",
    "b3FilterJointDef": "b3DefaultFilterJointDef",
    "b3ParallelJointDef": "b3DefaultParallelJointDef",
    "b3PrismaticJointDef": "b3DefaultPrismaticJointDef",
    "b3RevoluteJointDef": "b3DefaultRevoluteJointDef",
    "b3SphericalJointDef": "b3DefaultSphericalJointDef",
    "b3WeldJointDef": "b3DefaultWeldJointDef",
    "b3WheelJointDef": "b3DefaultWheelJointDef",
}

# Records the hand-written code needs on top of what the generated API reaches
EXTRA_RECORDS = ["b3RayResult", "b3BodyCastResult", "b3TreeStats", "b3ContactData", "b3PlaneResult",
                 "b3CollisionPlane", "b3PlaneSolverResult", "b3DistanceOutput", "b3SimplexCache",
                 "b3LocalManifold", "b3QueryFilter", "b3Capsule", "b3Sphere", "b3CastOutput",
                 "b3BodyPlaneResult", "b3BodyMoveEvent", "b3SensorBeginTouchEvent", "b3SensorEndTouchEvent",
                 "b3ContactBeginTouchEvent", "b3ContactEndTouchEvent", "b3ContactHitEvent", "b3DistanceInput",
                 "b3BoxCastInput"]


def record_name(c: str) -> str:
    return c[2:] if c.startswith("b3") else c


class Gen:
    def __init__(self) -> None:
        self.functions = parse_functions("box3d.h") + parse_functions("collision.h")
        self.structs, self.enums = parse_structs()
        self.c: list[str] = []
        self.h: list[str] = []
        self.pyi: dict[str, list[str]] = {}
        self.module_methods: list[str] = []
        self.records_done: set[str] = set()
        self.record_order: list[str] = []

    # records ------------------------------------------------------------------------------------

    def field_kind(self, s: str, f: Field, fields: list[Field]) -> str | None:
        """How a field of a record converts: a kind string, or None to leave it out."""
        if f.name in SKIP_FIELDS or "Fcn" in f.type or "Callback" in f.type or f.type == "void*":
            return None
        return "ok"

    def need_record(self, c: str) -> bool:
        """Make sure struct `c` has a record; False when it cannot be one."""
        if c in self.records_done:
            return True
        fields = self.structs.get(c)
        if not fields:
            return False
        for f in fields:
            if f.name in SKIP_FIELDS or f.type == "void*" or "Fcn" in f.type or "Callback" in f.type:
                continue
            base = f.type.replace("const ", "").rstrip("*")
            if f.type in TYPES or base in TYPES:
                if f.type.endswith("*") and f.type not in TYPES:
                    return False
                continue
            if f.type.endswith("*"):
                if self.count_of(f, fields) and self.need_record(base):
                    continue
                if base == "b3Vec3" and c == "b3ShapeProxy":
                    continue
                return False
            if not self.need_record(f.type):
                return False
        self.records_done.add(c)
        self.record_order.append(c)
        RECORDS[c] = record_name(c)
        return True

    def count_of(self, f: Field, fields: list[Field]) -> str | None:
        """The sibling field counting an array or pointer field, if any."""
        names = {x.name for x in fields}
        singular = f.name[:-1] if f.name.endswith("s") else f.name
        for candidate in (singular + "Count", "count", "pointCount" if f.name == "points" else ""):
            if candidate and candidate in names and candidate != f.name:
                return candidate
        if f.name in ("beginEvents", "endEvents", "hitEvents"):
            return f.name.replace("Events", "Count")
        if f.name == "moveEvents":
            return "moveCount"
        return None

    def emit_records(self) -> None:
        h, c = self.h, self.c
        for s in self.record_order:
            fields = self.structs[s]
            kept = [f for f in fields if self.keep_field(s, f, fields)]
            name = RECORDS[s]
            h.append(f"extern PyTypeObject* pyb3{name}_Type;")
            h.append(f"PyObject* pyb3_From{name}(const {s}* value);")
            c.append(f"PyTypeObject* pyb3{name}_Type = NULL;")
            c.append(f"static PyStructSequence_Field pyb3{name}_Fields[] = {{")
            for f in kept:
                c.append(f'    {{"{self.py_field(f)}", NULL}},')
            c.append("    {NULL},\n};")
            c.append(f'static PyStructSequence_Desc pyb3{name}_Desc = {{"jora.box3d.{name}", NULL, pyb3{name}_Fields, {len(kept)}}};')
            # to Python (array helpers first: field_to_py emits them)
            exprs = [self.field_to_py(s, f, fields) for f in kept]
            c.append(f"PyObject* pyb3_From{name}(const {s}* value) {{")
            c.append(f"    PyObject* record = PyStructSequence_New(pyb3{name}_Type);")
            c.append("    if (!record)\n        return NULL;")
            c.append("    PyObject* item;")
            for i, expr in enumerate(exprs):
                c.append(f"    item = {expr};")
                c.append("    if (!item) {\n        Py_DECREF(record);\n        return NULL;\n    }")
                c.append(f"    PyStructSequence_SetItem(record, {i}, item);")
            c.append("    return record;\n}")
            # from Python: a record or any sequence of the fields, in order
            if self.record_input(s, kept, fields):
                RECORD_INPUT[s] = True
                h.append(f"int pyb3_To{name}(PyObject* value, {s}* out, pyb3Cleanup* cleanup);")
                c.append(f"int pyb3_To{name}(PyObject* value, {s}* out, pyb3Cleanup* cleanup) {{")
                c.append(f"    if (pyb3_Fields(value, {len(kept)}, \"{name}\") < 0)\n        return -1;")
                c.append("    PyObject* item;\n    int failed;")
                for i, f in enumerate(kept):
                    c.append(f"    item = PySequence_GetItem(value, {i});\n    if (!item)\n        return -1;")
                    c.append(f"    failed = {self.field_from_py(f, 'item', 'out->' + f.name)};")
                    c.append("    Py_DECREF(item);\n    if (failed)\n        return -1;")
                c.append("    return 0;\n}")
            c.append("")

    def keep_field(self, s: str, f: Field, fields: list[Field]) -> bool:
        if f.name in SKIP_FIELDS or f.type == "void*" or "Fcn" in f.type or "Callback" in f.type:
            return False
        # a count beside its array is folded into the array's tuple
        for other in fields:
            if other is not f and (other.count or other.type.endswith("*")) and self.count_of(other, fields) == f.name:
                if not (s == "b3ShapeProxy"):
                    return False
        return True

    def py_field(self, f: Field) -> str:
        return RENAME_FIELDS.get(f.name, snake(f.name))

    def field_to_py(self, s: str, f: Field, fields: list[Field]) -> str:
        v = f"value->{f.name}"
        base = f.type.replace("const ", "").rstrip("*")
        if f.count or (f.type.endswith("*") and f.type not in TYPES):
            # an array (fixed, or a pointer with its count) becomes a tuple, built by a helper of its own
            count = self.count_of(f, fields)
            length = f"value->{count}" if count else f.count
            conv = TYPES[base].to_py.format(v=f"{v}[i]") if base in TYPES else f"pyb3_From{RECORDS[base]}(&{v}[i])"
            helper = f"pyb3_{RECORDS[s]}_{f.name}"
            self.c.append(f"static PyObject* {helper}(const {s}* value) {{")
            self.c.append(f"    int length = {v} ? (int)({length}) : 0;")
            self.c.append("    PyObject* tuple = PyTuple_New(length < 0 ? 0 : length);")
            self.c.append("    for (int i = 0; tuple && i < length; ++i) {")
            self.c.append(f"        PyObject* item = {conv};")
            self.c.append("        if (!item) {\n            Py_CLEAR(tuple);\n            break;\n        }")
            self.c.append("        PyTuple_SetItem(tuple, i, item);\n    }\n    return tuple;\n}")
            return f"{helper}(value)"
        if f.type in TYPES:
            return TYPES[f.type].to_py.format(v=v)
        return f"pyb3_From{RECORDS[f.type]}(&{v})"

    def record_input(self, s: str, kept: list[Field], fields: list[Field]) -> bool:
        for f in kept:
            base = f.type.replace("const ", "").rstrip("*")
            if s == "b3ShapeProxy":
                return False                       # proxies come in as (points, radius)
            if f.count or (f.type.endswith("*") and f.type not in TYPES):
                return False
            if f.type in TYPES:
                if not TYPES[f.type].from_py:
                    return False
                continue
            if f.type in ("b3ShapeProxy",):
                continue
            if not self.can_input(f.type):
                return False
        return True

    def can_input(self, s: str) -> bool:
        """Whether a record of struct `s` can be passed in (every kept field converts from Python)."""
        if not self.need_record(s):
            return False
        fields = self.structs[s]
        return self.record_input(s, [f for f in fields if self.keep_field(s, f, fields)], fields)

    def field_from_py(self, f: Field, obj: str, lvalue: str) -> str:
        if f.type in TYPES:
            t = TYPES[f.type]
            extra = ", cleanup" if t.cleanup else ""
            return f"{t.from_py}({obj}, &{lvalue}{extra}) < 0"
        return f"pyb3_To{RECORDS[f.type]}({obj}, &{lvalue}, cleanup) < 0"

    def pyi_of(self, ctype: str) -> str:
        """The stub type of a value going out."""
        if ctype in TYPES:
            return TYPES[ctype].pyi
        base = ctype.replace("const ", "").rstrip("*")
        if base in RECORDS:
            return RECORDS[base]
        return "Any"

    def pyi_in(self, ctype: str) -> str:
        """The stub type of a value coming in: what the converters accept."""
        if ctype in TYPES:
            out = TYPES[ctype].pyi
            return INPUT_PYI.get(out, out)
        base = ctype.replace("const ", "").rstrip("*")
        if base in RECORDS:
            return f"{RECORDS[base]} | Sequence[Any]"
        return "Any"

    # functions ----------------------------------------------------------------------------------

    def supported_param(self, p: Param) -> str | None:
        """'in', 'out' or 'struct-in' when the generator can pass this parameter, else None."""
        if p.type in TYPES and TYPES[p.type].from_py:
            return "in"
        if p.type in ("float*", "b3Vec3*"):
            return "out"
        base = p.type.replace("const ", "").rstrip("*")
        if p.type.startswith("const ") and p.type.endswith("*") and self.can_input(base):
            return "struct-in"
        if not p.type.endswith("*") and self.can_input(p.type):
            return "struct-value"
        return None

    def supported_ret(self, ret: str) -> bool:
        if ret == "void" or (ret in TYPES and TYPES[ret].to_py):
            return True
        return not ret.endswith("*") and self.need_record(ret)

    def ret_to_py(self, ret: str, v: str) -> str:
        if ret in TYPES:
            return TYPES[ret].to_py.format(v=v)
        return f"pyb3_From{RECORDS[ret]}(&{v})"

    def emit_call(self, fn: Function, first: int, call_args_prefix: list[str], py_name: str, lines: list[str]) -> list[str] | None:
        """C statements converting the Python arguments from index `first` on, calling `fn` and building
        the result; None when a type is not supported."""
        params = fn.params[first:]
        kinds = [self.supported_param(p) for p in params]
        if None in kinds or not self.supported_ret(fn.ret):
            return None
        ins = [p for p, k in zip(params, kinds) if k != "out"]
        required = len(ins)
        while required and ins[required - 1].name in DEFAULTS:
            required -= 1
        body = []
        body.append(f'    if (jora_Positional("{py_name}", nargs, {required}, {len(ins)}) < 0)\n        return NULL;')
        body.append("    pyb3Cleanup cleanup = {0};")
        call = list(call_args_prefix)
        outs = []
        k_in = 0
        for p, kind in zip(params, kinds):
            local = f"a_{p.name}"
            if kind == "out":
                base = p.type.rstrip("*")
                body.append(f"    {base} {local} = {{0}};")
                call.append(f"&{local}")
                outs.append((base, local))
                continue
            if kind == "in":
                t = TYPES[p.type]
                default = DEFAULTS.get(p.name)
                body.append(f"    {t.c} {local}{' = ' + default if default else ''};")
                cond = f"{t.from_py}(args[{k_in}], &{local}{', &cleanup' if t.cleanup else ''}) < 0"
                if default:
                    cond = f"(nargs > {k_in} && {cond})"
                body.append(f"    if ({cond})\n        goto fail;")
                call.append(f"&{local}" if p.type.startswith("const ") and p.type.endswith("*") and p.type not in ("const char*",) and t.c != p.type else local)
            else:
                base = p.type.replace("const ", "").rstrip("*")
                body.append(f"    {base} {local};")
                body.append(f"    if (pyb3_To{RECORDS[base]}(args[{k_in}], &{local}, &cleanup) < 0)\n        goto fail;")
                call.append(f"&{local}" if kind == "struct-in" else local)
            k_in += 1
        invocation = f"{fn.name}({', '.join(call)})"
        if fn.ret == "void":
            body.append(f"    {invocation};")
            results = []
        else:
            ctype = TYPES[fn.ret].c if fn.ret in TYPES else fn.ret
            body.append(f"    {ctype} r = {invocation};")
            results = [self.ret_to_py(fn.ret, "r")]
        for base, local in outs:
            results.append(TYPES[base].to_py.format(v=local))
        body.append("    pyb3_Release(&cleanup);")
        body.append("    if (pyb3_Check() < 0)\n        return NULL;")
        if not results:
            body.append("    Py_RETURN_NONE;")
        elif len(results) == 1:
            body.append(f"    return {results[0]};")
        else:
            body.append(f"    return Py_BuildValue(\"({'N' * len(results)})\", {', '.join(results)});")
        if ins:                                         # the conversions jump here
            body.append("fail:\n    pyb3_Release(&cleanup);\n    return NULL;")
        self.signatures[py_name] = (ins, required, outs, fn.ret)
        return body

    def stub_sig(self, ins: list[Param], required: int, outs: list, ret: str, self_arg: bool) -> str:
        args = ["self"] if self_arg else []
        for i, p in enumerate(ins):
            args.append(f"{snake(p.name)}: {self.pyi_in(p.type)}{' = ...' if i >= required else ''}")
        results = ([] if ret == "void" else [self.pyi_of(ret)]) + [self.pyi_of(b) for b, _ in outs]
        r = "None" if not results else results[0] if len(results) == 1 else f"tuple[{', '.join(results)}]"
        sig = ", ".join(args)
        if ins:
            sig += ", /"
        return f"({sig}) -> {r}"

    # classes ------------------------------------------------------------------------------------

    def emit_classes(self) -> None:
        byname = {f.name: f for f in self.functions}
        used = set()
        for cls, prefix, idtype, getter in CLASSES:
            fns = [f for f in self.functions if f.name.startswith(prefix) and f.name not in HANDWRITTEN and f.name not in LEFT_OUT]
            suffixes = {f.name[len(prefix):]: f for f in fns}
            props: dict[str, dict[str, Function]] = {}
            methods: list[tuple[str, Function]] = []

            def prop(name: str, kind: str, f: Function) -> None:
                props.setdefault(name, {})[kind] = f

            for suf, f in suffixes.items():
                extra = f.params[1:]
                if (cls, suf) in METHOD_RENAMES:
                    continue
                if suf.startswith("Get") and not extra and f.ret != "void":
                    prop(snake(suf[3:]), "get", f)
                elif suf.startswith("Is") and not extra and f.ret == "bool":
                    prop(snake(suf[2:]), "get", f)
                elif suf.startswith("Are") and not extra and f.ret == "bool":
                    prop(snake(suf[3:]), "get", f)
                else:
                    methods.append((suf, f))
            rest = []
            for suf, f in methods:
                extra = f.params[1:]
                if suf.startswith("Set") and len(extra) == 1 and snake(suf[3:]) in props and "get" in props[snake(suf[3:])]:
                    prop(snake(suf[3:]), "set", f)
                elif suf.startswith("Enable") and len(extra) == 1 and extra[0].type == "bool":
                    name = snake(suf[6:])
                    for candidate in (name + "_enabled", name):
                        if candidate in props and "get" in props[candidate]:
                            prop(candidate, "set", f)
                            break
                    else:
                        rest.append((suf, f))
                else:
                    rest.append((suf, f))
            if cls == "Body":                            # Enable()/Disable() + IsEnabled
                props["enabled"]["set_toggle"] = (byname["b3Body_Enable"], byname["b3Body_Disable"])
            getset, methoddefs, stub = [], [], []
            for name, kinds in sorted(props.items()):
                g = kinds["get"]
                used.add(g.name)
                fname = f"pyb3_{cls}_get_{name}"
                self.c.append(f"static PyObject* {fname}(PyObject* self, void* closure) {{")
                self.c.append(f"    {idtype} id;\n    if ({getter}(self, &id) < 0)\n        return NULL;")
                ctype = TYPES[g.ret].c if g.ret in TYPES else g.ret
                if not self.supported_ret(g.ret):
                    raise SystemExit(f"cannot return {g.ret} from {g.name}")
                self.c.append(f"    {ctype} r = {g.name}(id);")
                self.c.append(f"    return pyb3_Check() < 0 ? NULL : {self.ret_to_py(g.ret, 'r')};\n}}")
                setter = "NULL"
                pyt = self.pyi_of(g.ret)
                if "set" in kinds or "set_toggle" in kinds:
                    setter = f"pyb3_{cls}_set_{name}"
                    self.c.append(f"static int {setter}(PyObject* self, PyObject* value, void* closure) {{")
                    self.c.append(f"    {idtype} id;\n    if ({getter}(self, &id) < 0)\n        return -1;")
                    self.c.append('    if (!value) {\n        PyErr_SetString(PyExc_TypeError, "cannot delete");\n        return -1;\n    }')
                    if "set_toggle" in kinds:
                        on, off = kinds["set_toggle"]
                        used.update({on.name, off.name})
                        self.c.append("    int flag = PyObject_IsTrue(value);\n    if (flag < 0)\n        return -1;")
                        self.c.append(f"    if (flag)\n        {on.name}(id);\n    else\n        {off.name}(id);")
                    else:
                        s = kinds["set"]
                        used.add(s.name)
                        p = s.params[1]
                        kind = self.supported_param(p)
                        if kind == "in":
                            t = TYPES[p.type]
                            self.c.append(f"    {t.c} v;\n    pyb3Cleanup cleanup = {{0}};")
                            self.c.append(f"    if ({t.from_py}(value, &v{', &cleanup' if t.cleanup else ''}) < 0)\n        return -1;")
                        elif kind in ("struct-value", "struct-in"):
                            base = p.type.replace("const ", "").rstrip("*")
                            self.c.append(f"    {base} v;\n    pyb3Cleanup cleanup = {{0}};")
                            self.c.append(f"    if (pyb3_To{RECORDS[base]}(value, &v, &cleanup) < 0)\n        return -1;")
                        else:
                            raise SystemExit(f"cannot set {p.type} in {s.name}")
                        self.c.append(f"    {s.name}(id, {'&v' if kind == 'struct-in' else 'v'});\n    pyb3_Release(&cleanup);")
                    self.c.append("    return pyb3_Check();\n}")
                    value_type = "bool" if "set_toggle" in kinds else self.pyi_in(kinds["set"].params[1].type)
                    stub.append(f"    @property\n    def {name}(self) -> {pyt}: ...")
                    stub.append(f"    @{name}.setter\n    def {name}(self, value: {value_type}, /) -> None: ...")
                else:
                    stub.append(f"    @property\n    def {name}(self) -> {pyt}: ...")
                getset.append(f'    {{"{name}", {fname}, {setter}, NULL, NULL}},')
            for suf, f in sorted(rest, key=lambda x: x[0]):
                used.add(f.name)
                py_name = snake(suf)
                fname = f"pyb3_{cls}_{py_name}"
                body = self.emit_call(f, 1, ["id"], py_name, [])
                if body is None:
                    raise SystemExit(f"cannot generate {f.name}: {f.ret} {[p.type for p in f.params]} (add it to HANDWRITTEN or LEFT_OUT)")
                self.c.append(f"static PyObject* {fname}(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {{")
                self.c.append(f"    {idtype} id;\n    if ({getter}(self, &id) < 0)\n        return NULL;")
                self.c.extend(body)
                self.c.append("}")
                methoddefs.append(f'    {{"{py_name}", (PyCFunction)(void (*)(void)){fname}, METH_FASTCALL, NULL}},')
                ins, required, outs, ret = self.signatures[py_name]
                stub.append(f"    def {py_name}{self.stub_sig(ins, required, outs, ret, True)}: ...")
            self.c.append(f"PyGetSetDef pyb3{cls}_GenGetSet[] = {{")
            self.c.extend(getset)
            self.c.append("    {NULL},\n};")
            self.c.append(f"PyMethodDef pyb3{cls}_GenMethods[] = {{")
            self.c.extend(methoddefs)
            self.c.append("    {NULL},\n};\n")
            self.h.append(f"extern PyGetSetDef pyb3{cls}_GenGetSet[];\nextern PyMethodDef pyb3{cls}_GenMethods[];")
            self.pyi[cls] = stub
        self.used = used

    # free functions ----------------------------------------------------------------------------

    def emit_free(self) -> None:
        stub = []
        prefixes = tuple(p for _, p, _, _ in CLASSES) + ("b3Contact_", "b3RecPlayer_")
        for f in self.functions:
            if f.name in HANDWRITTEN or f.name in LEFT_OUT or f.name.startswith(prefixes) or f.name in self.used:
                continue
            py_name = snake(f.name[2:])
            body = self.emit_call(f, 0, [], py_name, [])
            if body is None:
                raise SystemExit(f"cannot generate {f.name}: {f.ret} {[p.type for p in f.params]} (add it to HANDWRITTEN or LEFT_OUT)")
            fname = f"pyb3_fn_{py_name}"
            self.c.append(f"static PyObject* {fname}(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {{")
            self.c.extend(body)
            self.c.append("}")
            self.module_methods.append(f'    {{"{py_name}", (PyCFunction)(void (*)(void)){fname}, METH_FASTCALL, NULL}},')
            ins, required, outs, ret = self.signatures[py_name]
            stub.append(f"def {py_name}{self.stub_sig(ins, required, outs, ret, False)}: ...")
        self.c.append("PyMethodDef pyb3_GenFunctions[] = {")
        self.c.extend(self.module_methods)
        self.c.append("    {NULL},\n};\n")
        self.h.append("extern PyMethodDef pyb3_GenFunctions[];")
        self.pyi["functions"] = stub

    # definitions -------------------------------------------------------------------------------

    def def_fields(self, s: str) -> list[Field]:
        out = []
        for f in self.structs[s]:
            if f.name == "base" and f.type == "b3JointDef":
                out.extend(Field(x.type, "base." + x.name, x.count) for x in self.def_fields("b3JointDef"))
            else:
                out.append(f)
        return out

    def emit_defs(self) -> None:
        for s, default in DEFS.items():
            name = record_name(s)
            fields = self.def_fields(s)
            kws, convs, stub = [], [], []
            for f in fields:
                leaf = f.name.split(".")[-1]
                if leaf in SKIP_FIELDS or f.type == "void*" or "Fcn" in f.type or "Callback" in f.type or f.count:
                    continue
                if leaf in ("materials", "materialCount"):
                    if leaf == "materials":
                        kws.append("materials")
                        convs.append(("materials", f"pyb3_ToMaterials(value, &def->materials, &def->materialCount, cleanup) < 0"))
                        stub.append("materials: Sequence[SurfaceMaterial | Sequence[Any]] = ...")
                    continue
                py = RENAME_FIELDS.get(leaf, snake(leaf))
                if f.type == "bool" and py.startswith("is_"):
                    py = py[3:]
                if f.type in TYPES and TYPES[f.type].from_py:
                    t = TYPES[f.type]
                    cond = f"{t.from_py}(value, &def->{f.name}{', cleanup' if t.cleanup else ''}) < 0"
                elif self.can_input(f.type):
                    cond = f"pyb3_To{RECORDS[f.type]}(value, &def->{f.name}, cleanup) < 0"
                else:
                    raise SystemExit(f"cannot parse {s}.{f.name}: {f.type}")
                kws.append(py)
                convs.append((py, cond))
                stub.append(f"{py}: {self.pyi_in(f.type)} = ...")
            fn = f"pyb3_Parse{name}"
            self.h.append(f"int {fn}({s}* def, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames, pyb3Cleanup* cleanup);")
            self.c.append(f"// {s} from keyword arguments; the defaults are {default}().")
            self.c.append(f"int {fn}({s}* def, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames, pyb3Cleanup* cleanup) {{")
            self.c.append(f"    *def = {default}();")
            self.c.append("    Py_ssize_t count = kwnames ? PyTuple_Size(kwnames) : 0;")
            self.c.append("    for (Py_ssize_t k = 0; k < count; ++k) {")
            self.c.append("        PyObject* key = PyTuple_GetItem(kwnames, k);\n        PyObject* value = args[nargs + k];")
            first = True
            for py, cond in convs:
                self.c.append(f'        {"if" if first else "} else if"} (PyUnicode_CompareWithASCIIString(key, "{py}") == 0) {{')
                self.c.append(f"            if ({cond})\n                return -1;")
                first = False
            if convs:
                self.c.append("        } else {")
                self.c.append('            PyErr_Format(PyExc_TypeError, "unexpected keyword argument %R", key);\n            return -1;\n        }')
            else:
                self.c.append('        PyErr_Format(PyExc_TypeError, "unexpected keyword argument %R", key);\n        return -1;')
            self.c.append("    }\n    return 0;\n}\n")
            self.pyi["def:" + name] = stub

    # constants ---------------------------------------------------------------------------------

    def emit_constants(self) -> None:
        lines, stub = [], []
        for enum, items in self.enums.items():
            if enum in ("b3TreeNodeFlags", "b3DebugMaterial"):
                continue
            for c_name, _ in items:
                if not c_name.startswith("b3_") or c_name.endswith("Count"):
                    continue
                py = snake(c_name[3:]).upper()
                lines.append(f'    {{"{py}", (long long){c_name}}},')
                stub.append(f"{py}: Final[int]")
        for header in ("constants.h", "types.h"):
            text = strip(open(os.path.join(INCLUDE, header), encoding="utf-8").read())
            for m in re.finditer(r"#define (B3_[A-Z0-9_]+)\s+(\d+|\(\s*1\s*<<\s*\w+\s*\)|\(\s*\d+\s*-.*\))\s*$", text, re.M):
                py = m.group(1)[3:]
                lines.append(f'    {{"{py}", (long long)({m.group(1)})}},')
                stub.append(f"{py}: Final[int]")
        self.c.append("const pyb3Constant pyb3_Constants[] = {")
        self.c.extend(lines)
        self.c.append("    {NULL, 0},\n};")
        self.h.append("typedef struct {\n    const char* name;\n    long long   value;\n} pyb3Constant;")
        self.h.append("extern const pyb3Constant pyb3_Constants[];")
        self.pyi["constants"] = stub + ["DEFAULT_CATEGORY_BITS: Final[int]", "DEFAULT_MASK_BITS: Final[int]"]

    # output ------------------------------------------------------------------------------------

    def run(self) -> None:
        self.signatures: dict[str, tuple] = {}
        for r in EXTRA_RECORDS:
            if not self.need_record(r):
                raise SystemExit(f"cannot make a record of {r}")
        body_start = len(self.c)
        self.emit_classes()
        self.emit_free()
        self.emit_defs()
        self.emit_constants()
        generated = self.c[body_start:]
        self.c = self.c[:body_start]
        self.emit_records()
        self.c = self.c + generated
        self.write()

    def write(self) -> None:
        banner = "// Generated by tools/gen_box3d.py from Box3D's headers: do not edit.\n"
        h = [banner, "#ifndef JORA_PYBOX3D_GEN_H", "#define JORA_PYBOX3D_GEN_H", "", "#include <common.h>", ""]
        h += self.h
        h += ["", "int pyb3_DefineRecords(PyObject* module);", "", "#endif", ""]
        open(os.path.join(OUT, "gen.h"), "w", encoding="utf-8", newline="\n").write("\n".join(h))
        c = [banner, "#include <gen.h>", ""]
        c += self.c
        c.append("int pyb3_DefineRecords(PyObject* module) {")
        for s in self.record_order:
            n = RECORDS[s]
            c.append(f"    if (!pyb3{n}_Type && !(pyb3{n}_Type = PyStructSequence_NewType(&pyb3{n}_Desc)))\n        return -1;")
            c.append(f'    if (PyModule_AddObjectRef(module, "{n}", (PyObject*)pyb3{n}_Type) < 0)\n        return -1;')
        c.append("    return 0;\n}")
        open(os.path.join(OUT, "gen.c"), "w", encoding="utf-8", newline="\n").write("\n".join(c) + "\n")
        self.write_stub()

    def write_stub(self) -> None:
        """box3d.pyi: tools/box3d.pyi.in with its markers filled.

        # @records          the record types
        # @class:<Name>     the generated members of a class (inside its body)
        # @functions        the generated module functions
        # @constants        the constants
        @def:<Def>          (inside a signature) the keyword parameters of a definition
        """
        records = []
        for s in self.record_order:
            fields = [f for f in self.structs[s] if self.keep_field(s, f, self.structs[s])]
            types = []
            for f in fields:
                base = f.type.replace("const ", "").rstrip("*")
                if f.count or (f.type.endswith("*") and f.type not in TYPES):
                    types.append(f"tuple[{self.pyi_of(base)}, ...]")
                else:
                    types.append(self.pyi_of(f.type))
            records.append(f"@final\nclass {RECORDS[s]}(structseq[Any], tuple[{', '.join(types)}]):")
            for f, t in zip(fields, types):
                records.append(f"    @property\n    def {self.py_field(f)}(self) -> {t}: ...")
            records.append("")
        template = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "box3d.pyi.in"), encoding="utf-8").read()
        out = []
        for line in template.split("\n"):
            marker = line.strip()
            if marker == "# @records":
                out.extend(records)
            elif marker.startswith("# @class:"):            # inside a class body: members come indented
                out.extend(self.pyi.get(marker[9:], []))
            elif marker == "# @functions":
                out.extend(self.pyi["functions"])
            elif marker == "# @constants":
                out.extend(self.pyi["constants"])
            else:
                out.append(re.sub(r"@def:(\w+)", lambda m: ", ".join(self.pyi["def:" + m.group(1)]), line))
        header = "# Generated by tools/gen_box3d.py from tools/box3d.pyi.in and Box3D's headers: edit those.\n"
        open(os.path.join(OUT, "box3d.pyi"), "w", encoding="utf-8", newline="\n").write(header + "\n".join(out))


if __name__ == "__main__":
    Gen().run()
    print("generated")
