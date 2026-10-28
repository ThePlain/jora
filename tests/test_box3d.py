"""jora.box3d: Box3D through its Python face, physics checked against plain formulas."""

from __future__ import annotations

import array
import gc
import math
import os
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import box3d as b  # noqa: E402
from jora.math import f32quat, f32vec3  # noqa: E402

DT = 1.0 / 60.0


def close(u, v, eps: float = 1e-4) -> bool:
    u, v = list(u), list(v)
    return len(u) == len(v) and all(abs(a - c) <= eps * max(1.0, abs(c)) for a, c in zip(u, v))


@pytest.fixture
def world():
    w = b.create_world(gravity=(0, -10, 0))
    yield w
    w.destroy()


def ground(world, half: float = 20.0, **shape):
    body = b.create_body(world, type=b.STATIC_BODY)
    b.create_hull_shape(body, b.make_box_hull(half, 1.0, half), **shape)     # top face at y = 1
    return body


def ball(world, y: float = 5.0, radius: float = 0.5, **shape):
    body = b.create_body(world, type=b.DYNAMIC_BODY, position=(0, y, 0))
    b.create_sphere_shape(body, ((0, 0, 0), radius), density=1.0, **shape)
    return body


def run(world, seconds: float, **kw) -> None:
    for _ in range(round(seconds / DT)):
        world.step(DT, 4)


# module -----------------------------------------------------------------------------------------

def test_version_and_constants():
    assert b.get_version() == (0, 1, 0)
    assert (b.STATIC_BODY, b.KINEMATIC_BODY, b.DYNAMIC_BODY) == (0, 1, 2)
    assert b.DEFAULT_CATEGORY_BITS == b.DEFAULT_MASK_BITS == 2 ** 64 - 1
    assert b.SPHERE_SHAPE != b.HULL_SHAPE and b.REVOLUTE_JOINT != b.WELD_JOINT
    for cls in (b.World, b.Body, b.Shape, b.Joint, b.Hull, b.Contact, b.DynamicTree):
        with pytest.raises(TypeError):
            cls()


# worlds -----------------------------------------------------------------------------------------

def test_a_world_takes_its_definition_as_keywords(world):
    assert world.valid and world.gravity == f32vec3(0, -10, 0)
    world.gravity = (0, 0, -3)
    assert tuple(world.gravity) == (0, 0, -3)
    assert world.sleeping_enabled and world.continuous_enabled
    world.sleeping_enabled = False
    assert not world.sleeping_enabled
    assert world.awake_body_count == 0 and world.counters.body_count == 0
    assert isinstance(world.profile, b.Profile) and world.worker_count == 1
    world.data = {"level": 1}
    assert world.data == {"level": 1}
    with pytest.raises(TypeError, match="unexpected keyword argument 'gravitee'"):
        b.create_world(gravitee=(0, 0, 0))
    with pytest.raises(TypeError):
        b.create_world(gravity="down")


def test_a_destroyed_world_takes_everything_with_it():
    w = b.create_world()
    body = ball(w)
    shape = body.shapes[0]
    w.destroy()
    w.destroy()
    assert not w.valid and not body.valid and not shape.valid and repr(w) == "World(destroyed)"
    with pytest.raises(RuntimeError, match="world is destroyed"):
        w.step(DT)
    with pytest.raises(RuntimeError, match="body is destroyed"):
        body.position
    with pytest.raises(RuntimeError):
        b.create_body(w)


def test_a_world_in_a_cycle_through_its_bodies_is_collected():
    w = b.create_world()
    body = ball(w)
    body.data = w                                                      # body -> world -> body
    w.data = body
    del w, body
    gc.collect()                                                       # nothing left: no crash, no leak warning


# physics ----------------------------------------------------------------------------------------

def test_free_fall_follows_the_formula(world):
    body = ball(world, y=100.0)
    world.sleeping_enabled = False
    run(world, 1.0)
    # semi-implicit Euler over 60 steps of 4 substeps: within a percent of y0 - g t^2 / 2
    assert body.position.y == pytest.approx(100.0 - 0.5 * 10.0 * 1.0 ** 2, rel=0.01)
    assert body.linear_velocity.y == pytest.approx(-10.0, rel=0.01)


def test_a_ball_comes_to_rest_on_the_ground_and_sleeps(world):
    ground(world)
    body = ball(world, y=5.0, radius=0.5)
    run(world, 4.0)
    assert body.position.y == pytest.approx(1.5, abs=0.02) and not body.awake


def test_impulses_forces_and_mass(world):
    body = ball(world, y=0.0, radius=0.5)
    assert body.mass == pytest.approx(4 / 3 * math.pi * 0.125, rel=1e-5)      # density 1
    world.gravity = (0, 0, 0)
    body.apply_linear_impulse_to_center((body.mass * 2.0, 0, 0))        # 2 m/s along x
    assert close(body.linear_velocity, (2, 0, 0))
    run(world, 1.0)
    assert body.position.x == pytest.approx(2.0, rel=1e-3)
    body.linear_velocity = (0, 0, 0)
    body.apply_angular_impulse((0, 1, 0))
    assert body.angular_velocity.y > 0
    md = body.mass_data
    assert isinstance(md, b.MassData) and md.mass == pytest.approx(body.mass)
    body.mass_data = (10.0, (0, 0, 0), md.inertia)
    assert body.mass == pytest.approx(10.0)


def test_body_state_round_trips(world):
    body = b.create_body(world, type=b.DYNAMIC_BODY, position=(1, 2, 3), name="crate", linear_damping=0.5,
                         rotation=f32quat.axis_angle(f32vec3(0, 1, 0), 0.5), awake=False, bullet=True)
    assert body.name == "crate" and body.linear_damping == 0.5 and body.bullet and not body.awake
    assert close(body.position, (1, 2, 3)) and close(body.rotation, f32quat.axis_angle(f32vec3(0, 1, 0), 0.5), 1e-6)
    position, rotation = body.transform
    assert position == body.position and rotation == body.rotation
    body.set_transform((4, 5, 6), (0, 0, 0, 1))
    assert close(body.position, (4, 5, 6))
    assert close(body.get_world_point((1, 0, 0)), (5, 5, 6)) and close(body.get_local_point((5, 5, 6)), (1, 0, 0))
    body.type = b.KINEMATIC_BODY
    assert body.type == b.KINEMATIC_BODY
    body.enabled = False
    assert not body.enabled
    body.enabled = True
    locks = body.motion_locks
    assert isinstance(locks, b.MotionLocks) and not locks.linear_x
    body.motion_locks = (True, False, False, False, False, False)
    assert body.motion_locks.linear_x
    assert body.world is world


# ownership --------------------------------------------------------------------------------------

def test_one_object_per_id_everywhere(world):
    body = ball(world)
    shape = body.shapes[0]
    assert body.shapes[0] is shape and shape.body is body and shape.world is world
    floor = ground(world)
    joint = b.create_weld_joint(world, body_a=floor, body_b=body)
    assert body.joints == (joint,) and joint.body_a is floor and joint.body_b is body
    body.data = "hero"
    assert shape.body.data == "hero"


def test_destroying_a_body_takes_its_shapes_and_joints(world):
    floor = ground(world)
    body = ball(world)
    shape = body.shapes[0]
    joint = b.create_distance_joint(world, body_a=floor, body_b=body, length=3.0)
    body.destroy()
    body.destroy()
    assert not body.valid and not shape.valid and not joint.valid and floor.valid
    assert repr(body) == "Body(destroyed)" and floor.joints == ()
    for call in (lambda: shape.friction, lambda: joint.length, lambda: body.apply_force_to_center((1, 0, 0))):
        with pytest.raises(RuntimeError, match="destroyed"):
            call()


def test_destroying_a_shape_or_a_joint_alone(world):
    body = ball(world)
    extra = b.create_capsule_shape(body, ((0, 0, 0), (0, 1, 0), 0.25))
    assert len(body.shapes) == 2
    extra.destroy()
    assert not extra.valid and len(body.shapes) == 1
    joint = b.create_motor_joint(world, body_a=ground(world), body_b=body)
    joint.destroy(False)
    assert not joint.valid and body.valid


# shapes -----------------------------------------------------------------------------------------

def test_every_kind_of_shape(world):
    floor = b.create_body(world, type=b.STATIC_BODY)
    body = b.create_body(world, type=b.DYNAMIC_BODY)
    sphere = b.create_sphere_shape(body, ((0, 0, 0), 0.5))                  # density 1000 by default: water
    capsule = b.create_capsule_shape(body, ((0, -1, 0), (0, 1, 0), 0.25))
    hull = b.create_hull_shape(body, b.make_box_hull(1, 2, 3))
    scaled = b.create_transformed_hull_shape(body, b.make_cube_hull(1), ((0, 5, 0), (0, 0, 0, 1)), (1, 2, 1))
    mesh = b.create_mesh_shape(floor, b.create_grid_mesh(4, 4, 1.0, 1, True), (1, 1, 1))
    field = b.create_height_field_shape(floor, b.create_grid(5, 5, (1, 1, 1), False))
    compound = b.create_compound_shape(floor, b.create_compound(spheres=[(((0, 0, 0), 1.0),)]))
    kinds = [s.type for s in (sphere, capsule, hull, scaled, mesh, field, compound)]
    assert kinds == [b.SPHERE_SHAPE, b.CAPSULE_SHAPE, b.HULL_SHAPE, b.HULL_SHAPE, b.MESH_SHAPE, b.HEIGHT_SHAPE, b.COMPOUND_SHAPE]
    assert sphere.sphere.radius == 0.5 and capsule.capsule.radius == 0.25
    assert hull.hull.volume == pytest.approx(48.0, rel=1e-4) and sphere.hull is None
    assert isinstance(mesh.mesh[0], b.MeshData) and isinstance(field.height_field, b.HeightField)
    sphere.sphere = ((0, 0, 0), 0.75)
    assert sphere.sphere.radius == 0.75
    sphere.friction = 0.9
    sphere.restitution = 0.5
    assert sphere.friction == pytest.approx(0.9) and sphere.restitution == pytest.approx(0.5)
    material = sphere.surface_material
    assert isinstance(material, b.SurfaceMaterial) and material.friction == pytest.approx(0.9)
    sphere.set_filter((2, 5, 0), True)
    assert tuple(sphere.filter) == (2, 5, 0)
    assert sphere.compute_mass_data().mass == pytest.approx(1000 * 4 / 3 * math.pi * 0.75 ** 3, rel=1e-5)


def test_a_shape_keeps_the_mesh_box3d_reads(world):
    floor = b.create_body(world, type=b.STATIC_BODY)
    data = b.create_grid_mesh(8, 8, 1.0, 1, True)
    shape = b.create_mesh_shape(floor, data, (1, 1, 1))
    keep = id(data)
    del data
    gc.collect()
    assert id(shape.mesh[0]) == keep                                   # still alive: the shape holds it
    hit = world.cast_ray_closest((2, 5, 2), (0, -10, 0))
    assert hit.hit and hit.shape is shape


def test_shape_definitions_are_checked(world):
    body = b.create_body(world, type=b.DYNAMIC_BODY)
    with pytest.raises(TypeError, match="unexpected keyword"):
        b.create_sphere_shape(body, ((0, 0, 0), 1), dense=2)
    with pytest.raises(TypeError):
        b.create_sphere_shape(body, (0, 0, 0))
    with pytest.raises(TypeError):
        b.create_hull_shape(body, "box")
    with pytest.raises(TypeError):
        b.create_sphere_shape("body", ((0, 0, 0), 1))


# joints -----------------------------------------------------------------------------------------

def test_every_kind_of_joint(world):
    a = b.create_body(world, type=b.STATIC_BODY)
    c = ball(world)
    made = [
        (b.create_parallel_joint, b.ParallelJoint), (b.create_distance_joint, b.DistanceJoint),
        (b.create_filter_joint, b.FilterJoint), (b.create_motor_joint, b.MotorJoint),
        (b.create_prismatic_joint, b.PrismaticJoint), (b.create_revolute_joint, b.RevoluteJoint),
        (b.create_spherical_joint, b.SphericalJoint), (b.create_weld_joint, b.WeldJoint),
        (b.create_wheel_joint, b.WheelJoint),
    ]
    for factory, cls in made:
        joint = factory(world, body_a=a, body_b=c)
        assert type(joint) is cls and isinstance(joint, b.Joint) and joint.body_b is c
    assert len(c.joints) == 9
    with pytest.raises(TypeError, match="body_a and body_b"):
        b.create_weld_joint(world, body_a=a)


def test_a_revolute_motor_turns_its_body(world):
    hub = b.create_body(world, type=b.STATIC_BODY)
    wheel = b.create_body(world, type=b.DYNAMIC_BODY)
    b.create_sphere_shape(wheel, ((0, 0, 0), 0.5), density=1.0)
    world.gravity = (0, 0, 0)
    joint = b.create_revolute_joint(world, body_a=hub, body_b=wheel, enable_motor=True, motor_speed=2.0,
                                    max_motor_torque=1000.0)
    assert joint.motor_enabled and joint.motor_speed == 2.0 and joint.max_motor_torque == 1000.0
    run(world, 0.5)
    assert wheel.angular_velocity.length == pytest.approx(2.0, rel=0.02)
    joint.motor_speed = -1.0
    assert joint.motor_speed == -1.0
    joint.limit_enabled = True
    joint.set_limits(-0.5, 0.5)
    assert (joint.lower_limit, joint.upper_limit) == (-0.5, 0.5)
    hertz, damping = joint.get_constraint_tuning()
    assert hertz > 0 and damping >= 0


def test_a_distance_joint_holds_its_length(world):
    anchor = b.create_body(world, type=b.STATIC_BODY, position=(0, 10, 0))
    bob = ball(world, y=7.0, radius=0.25)
    joint = b.create_distance_joint(world, body_a=anchor, body_b=bob, length=3.0)
    bob.linear_velocity = (3, 0, 0)
    run(world, 2.0)
    assert joint.current_length == pytest.approx(3.0, abs=0.02) and joint.length == 3.0


# events -----------------------------------------------------------------------------------------

def test_move_contact_hit_and_sensor_events(world):
    ground(world, enable_hit_events=True)
    body = ball(world, y=3.0, enable_contact_events=True, enable_hit_events=True)
    sensor_body = b.create_body(world, type=b.STATIC_BODY, position=(0, 2.5, 0))
    sensor = b.create_sphere_shape(sensor_body, ((0, 0, 0), 0.25), sensor=True, enable_sensor_events=True)   # isSensor
    body.shapes[0].sensor_events_enabled = True
    world.step(DT)
    moves = world.body_events()
    assert len(moves) == 1 and moves[0].body is body and isinstance(moves[0].transform[0], f32vec3)
    begun, hits, sensed = [], [], list(world.sensor_events()[0])       # the ball starts inside the sensor's reach
    for _ in range(120):
        world.step(DT)
        begin, end, hit = world.contact_events()
        begun += begin
        hits += hit
        sensed += world.sensor_events()[0]
    assert any(e.shape_b is body.shapes[0] or e.shape_a is body.shapes[0] for e in begun)
    assert all(isinstance(e.contact, b.Contact) for e in begun)
    assert hits and hits[0].approach_speed > 0
    assert any(e.sensor is sensor and e.visitor is body.shapes[0] for e in sensed)


def test_a_joint_past_its_force_threshold_is_reported(world):
    anchor = b.create_body(world, type=b.STATIC_BODY, position=(0, 10, 0))
    weight = ball(world, y=8.0, radius=0.5)
    joint = b.create_weld_joint(world, body_a=anchor, body_b=weight, force_threshold=0.1)
    seen = []
    for _ in range(30):
        world.step(DT)
        seen += world.joint_events()
    assert joint in seen


def test_contacts_are_values(world):
    ground(world)
    body = ball(world, y=1.5)
    world.step(DT)
    data = body.contact_data()
    assert data and data[0].manifolds and data[0].manifolds[0].points
    contact = data[0].contact
    assert contact.valid and contact == data[0].contact and hash(contact) == hash(data[0].contact)
    assert contact.data().shape_b in (body.shapes[0], data[0].shape_a)
    body.destroy()
    world.step(DT)
    assert not contact.valid
    with pytest.raises(RuntimeError, match="gone"):
        contact.data()


# queries ----------------------------------------------------------------------------------------

def test_ray_casts(world):
    floor = ground(world)
    target = ball(world, y=5.0)
    hit = world.cast_ray_closest((0, 10, 0), (0, -20, 0))
    assert hit.hit and hit.shape is target.shapes[0] and close(hit.point, (0, 5.5, 0), 1e-3) and close(hit.normal, (0, 1, 0))
    seen = []
    stats = world.cast_ray((0, 10, 0), (0, -20, 0), None, lambda *hit: seen.append(hit) or 1.0)
    assert isinstance(stats, b.TreeStats) and {h[0] for h in seen} == {target.shapes[0], floor.shapes[0]}
    shape, point, normal, fraction, material, triangle, child = seen[0]
    assert isinstance(point, f32vec3) and 0 <= fraction <= 1
    only_floor = (b.DEFAULT_CATEGORY_BITS, 0, 0, None)                 # a mask that hits nothing
    assert not world.cast_ray_closest((0, 10, 0), (0, -20, 0), only_floor).hit
    miss = world.cast_ray_closest((50, 10, 0), (0, -20, 0))
    assert not miss.hit and miss.shape is None
    on_body = target.cast_ray((0, 10, 0), (0, -20, 0))
    assert on_body.hit and on_body.shape is target.shapes[0]


def test_overlaps_and_shape_casts(world):
    floor = ground(world)
    a = ball(world, y=5.0)
    found = []
    world.overlap_aabb(((-1, 4, -1), (1, 6, 1)), None, lambda s: found.append(s) or True)
    assert found == [a.shapes[0]]
    found.clear()
    world.overlap_shape((0, 5, 0), ([(0, 0, 0)], 0.1), None, lambda s: found.append(s) or True)
    assert found == [a.shapes[0]]
    cast = []
    world.cast_shape((0, 10, 0), ([(0, 0, 0)], 0.25), (0, -20, 0), None, lambda *h: cast.append(h) or h[3])
    assert cast and cast[-1][0] is a.shapes[0]
    assert a.overlap_shape((0, 5, 0), (array.array("f", [0, 0, 0]), 0.1))
    assert floor.cast_shape((0, 5, 0), ([(0, 0, 0)], 0.5), (0, -10, 0)).hit


def test_the_character_mover(world):
    ground(world)
    mover = ((0, 0.5, 0), (0, 1.5, 0), 0.5)
    fraction = world.cast_mover((0, 3, 0), mover, (0, -5, 0))
    assert 0 < fraction < 1                                            # it lands on the floor on the way
    planes = []
    world.collide_mover((0, 0.6, 0), mover, None, lambda s, p: planes.extend(p) or True)
    assert planes and isinstance(planes[0], b.PlaneResult)
    floor_plane = (((0, 1, 0), 0.0), 1.0, 0.0, True)                    # (plane, push_limit, push, clip_velocity)
    result, solved = b.solve_planes((1, -1, 0), [floor_plane])
    assert isinstance(result, b.PlaneSolverResult) and result.delta.y > -0.01 and solved[0].push > 0
    assert close(b.clip_vector((1, -1, 0), solved), (1, 0, 0))         # only planes the solver pushed clip
    assert close(b.clip_vector((1, -1, 0), [floor_plane]), (1, -1, 0))


def test_a_query_callback_exception_is_raised_by_the_query(world):
    ball(world)

    def boom(*args):
        raise ValueError("from the query")

    with pytest.raises(ValueError, match="from the query"):
        world.cast_ray((0, 10, 0), (0, -20, 0), None, boom)
    with pytest.raises(ValueError):
        world.overlap_aabb(((-5, -5, -5), (5, 10, 5)), None, boom)
    assert world.cast_ray_closest((0, 10, 0), (0, -20, 0)).hit         # nothing left pending


# step callbacks ---------------------------------------------------------------------------------

def test_a_custom_filter_lets_a_ball_fall_through(world):
    ground(world, enable_custom_filtering=True)
    body = ball(world, y=3.0, enable_custom_filtering=True)
    calls = []
    world.custom_filter_callback = lambda a, c: calls.append((a, c)) or False
    run(world, 1.0)
    assert calls and body.position.y < 0                              # nothing stopped it
    world.custom_filter_callback = None
    assert world.custom_filter_callback is None


def test_pre_solve_friction_and_restitution_callbacks(world):
    ground(world, enable_pre_solve_events=True)
    body = ball(world, y=1.6, enable_pre_solve_events=True)
    seen, frictions = [], []
    world.pre_solve_callback = lambda a, c, point, normal: seen.append((point, normal)) or True
    world.friction_callback = lambda fa, ma, fb, mb: frictions.append((fa, fb)) or 0.0
    world.restitution_callback = lambda ra, ma, rb, mb: 0.0
    run(world, 0.5)
    assert seen and isinstance(seen[0][0], f32vec3) and frictions
    assert body.position.y == pytest.approx(1.5, abs=0.05)


def test_a_step_callback_exception_is_raised_by_the_step(world):
    ground(world, enable_custom_filtering=True)
    ball(world, y=1.6, enable_custom_filtering=True)

    def boom(a, c):
        raise KeyError("from the step")

    world.custom_filter_callback = boom
    with pytest.raises(KeyError, match="from the step"):
        run(world, 0.5)


def test_callbacks_on_worker_threads():
    w = b.create_world(gravity=(0, -10, 0), worker_count=4)
    try:
        assert w.worker_count == 4
        ground(w, enable_custom_filtering=True)
        balls = [b.create_body(w, type=b.DYNAMIC_BODY, position=(x * 1.1, 2 + y * 1.1, 0)) for x in range(10) for y in range(10)]
        for body in balls:
            b.create_sphere_shape(body, ((0, 0, 0), 0.5), density=1.0, enable_custom_filtering=True)
        calls = []
        w.custom_filter_callback = lambda a, c: calls.append(1) or True
        run(w, 1.0)
        assert calls and all(body.position.y > 0.9 for body in balls)
    finally:
        w.destroy()


def test_explosions_push_bodies_away(world):
    world.gravity = (0, 0, 0)
    body = ball(world, y=0.0)
    body.set_transform((2, 0, 0), (0, 0, 0, 1))
    world.explode(position=(0, 0, 0), radius=5.0, falloff=1.0, impulse_per_area=10.0)
    world.step(DT)
    assert body.linear_velocity.x > 0


# geometry ---------------------------------------------------------------------------------------

def test_hulls_from_points_and_makers():
    corners = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    cube = b.create_hull(corners)
    assert cube.vertex_count == 8 and cube.face_count == 6 and cube.volume == pytest.approx(8.0, rel=1e-4)
    assert cube.aabb == (f32vec3(-1, -1, -1), f32vec3(1, 1, 1)) and len(cube.planes) == 6
    assert b.create_hull(array.array("f", [c for p in corners for c in p])).volume == pytest.approx(8.0, rel=1e-4)
    assert b.make_box_hull(1, 2, 3).volume == pytest.approx(48.0, rel=1e-4)
    cylinder = b.create_cylinder(2.0, 1.0, 0.0, 32)
    assert cylinder.volume == pytest.approx(math.pi * 2.0, rel=0.02)
    with pytest.raises(ValueError):
        b.create_hull([(0, 0, 0)])
    assert b.compute_hull_mass(cube, 2.0).mass == pytest.approx(16.0, rel=1e-4)


def test_meshes_and_height_fields():
    vertices = [(0, 0, 0), (1, 0, 0), (0, 0, 1), (1, 0, 1)]
    mesh = b.create_mesh(vertices, array.array("i", [0, 2, 1, 1, 2, 3]))
    assert (mesh.vertex_count, mesh.triangle_count) == (4, 2) and len(mesh.triangles) == 2
    with pytest.raises(ValueError):
        b.create_mesh(vertices, [0, 1])
    with pytest.raises(ValueError):
        b.create_mesh(vertices, [0, 1, 9])
    heights = array.array("f", [0.0] * 9)
    field = b.create_height_field(heights, 3, 3, (1, 1, 1))
    assert (field.column_count, field.row_count) == (3, 3)
    with pytest.raises(ValueError):
        b.create_height_field([0.0] * 8, 3, 3, (1, 1, 1))
    triangles = []
    b.query_mesh((mesh, (1, 1, 1)), ((-1, -1, -1), (2, 1, 2)), lambda a, c, d, i: triangles.append(i) or True)
    assert sorted(triangles) == [0, 1]


def test_compounds_clone_what_they_are_made_of():
    hull = b.make_box_hull(1, 1, 1)
    compound = b.create_compound(spheres=[(((0, 0, 0), 1.0),)], capsules=[(((0, 0, 0), (0, 1, 0), 0.2), None)],
                                 hulls=[(hull, ((0, 2, 0), (0, 0, 0, 1)))],
                                 meshes=[(b.create_grid_mesh(2, 2, 1.0, 1, True), ((0, 0, 0), (0, 0, 0, 1)), (1, 1, 1))])
    assert (compound.sphere_count, compound.capsule_count, compound.hull_count, compound.mesh_count) == (1, 1, 1, 1)
    del hull
    gc.collect()
    assert compound.hull_count == 1


def test_free_collision_functions():
    sphere = ((0, 0, 0), 1.0)
    assert b.compute_sphere_mass(sphere, 1.0).mass == pytest.approx(4 / 3 * math.pi, rel=1e-5)
    out = b.ray_cast_sphere(sphere, ((0, 5, 0), (0, -10, 0), 1.0))
    assert out.hit and out.fraction == pytest.approx(0.4, rel=1e-4)
    manifold = b.collide_spheres(sphere, ((0, 0, 0), 1.0), ((1.5, 0, 0), (0, 0, 0, 1)))
    assert len(manifold.points) == 1 and close(manifold.normal, (1, 0, 0)) and manifold.points[0].separation == pytest.approx(-0.5, rel=1e-4)
    apart = b.collide_spheres(sphere, sphere, ((5, 0, 0), (0, 0, 0, 1)))
    assert apart.points == ()
    distance = b.shape_distance((([(0, 0, 0)], 0.0), ([(3, 4, 0)], 0.0), ((0, 0, 0), (0, 0, 0, 1)), True))
    assert distance.distance == pytest.approx(5.0, rel=1e-5)
    hulls = b.collide_hulls(b.make_cube_hull(1), b.make_cube_hull(1), ((1.5, 0, 0), (0, 0, 0, 1)))
    assert hulls.points and all(p.separation < 0 for p in hulls.points)
    up = [(-5, 0, -5), (0, 0, 5), (5, 0, -5)]                            # counter-clockwise from above: facing +y
    assert b.collide_sphere_and_triangle(((0, 0.5, 0), 1.0), up).points
    assert not b.collide_sphere_and_triangle(((0, 0.5, 0), 1.0), up[::-1]).points   # one-sided


def test_a_dynamic_tree_on_its_own():
    tree = b.create_dynamic_tree()
    proxies = [tree.create_proxy(((i, 0, 0), (i + 0.5, 0.5, 0.5)), b.DEFAULT_CATEGORY_BITS, 100 + i) for i in range(10)]
    assert tree.proxy_count == 10 and tree.height > 0
    found = []
    tree.query(((2, 0, 0), (4, 1, 1)), b.DEFAULT_MASK_BITS, False, lambda proxy, data: found.append(data) or True)
    assert sorted(found) == [102, 103, 104]
    hits = []
    tree.ray_cast(((-1, 0.25, 0.25), (20, 0, 0), 1.0), b.DEFAULT_MASK_BITS, False,
                  lambda ray, proxy, data: hits.append(data) or ray.max_fraction)
    assert sorted(hits) == list(range(100, 110))
    tree.move_proxy(proxies[0], ((50, 0, 0), (51, 1, 1)))
    tree.destroy_proxy(proxies[1])
    assert tree.proxy_count == 9 and tree.root_bounds[1].x >= 51
    tree.rebuild(True)
    tree.validate()
    tree.destroy()
    with pytest.raises(RuntimeError):
        tree.proxy_count
