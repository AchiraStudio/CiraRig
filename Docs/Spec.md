# CiraRig 0.1 spec

CiraRig is a set of Control Rig nodes for procedural look and aim, layered on top of
existing animation. Version 0.1 covers third-person look/aim only.

## Conventions

- All positions are in rig (global) space.
- A "frame" rotation means X = forward, Y = right, Z = up.
- Angles exposed on nodes are in degrees.
- Each node works from the incoming pose; limits are measured from that pose.

## Node: Cira Clamp Aim Target

Keeps a target inside the range the character can reasonably aim at.

| Input | Meaning | Default |
|---|---|---|
| Target | Raw target position | |
| Space | Origin and forward direction of the range (place the origin near eye height) | yaw 90, height 150 |
| Yaw Range | Min/max left-right angle | -110 to 110 |
| Pitch Range | Min/max down-up angle | -60 to 60 |
| Hysteresis Degrees | Beyond this yaw the target counts as "behind", and the side already chosen is kept. 180 turns it off | 150 |
| Reset | Forget the remembered side | false |

Output: **Result**, the target with yaw and pitch limited and distance unchanged.

## Node: Cira Aim Chain

Rotates a chain of bones, parent first, so that a ray from the aim element passes
through the target.

| Input | Meaning | Default |
|---|---|---|
| Target | Position to aim at | |
| Aim Element | Element that aims (head, eye or point-of-view bone) | |
| Aim Offset | Ray start, local to the aim element | 0,0,0 |
| Aim Axis | Ray direction, local to the aim element | 0,1,0 |
| Bones | Chain entries, see below | |
| Limbs | Limbs whose end must stay where the animation put it (normally the feet) | |
| World Up | Used to keep the aim element upright | 0,0,1 |
| Upright Fade Degrees | Upright correction fades out this close to straight up or down | 20 |
| Weight | Blend of the whole node | 1 |

Output: **Aim Error Degrees**, the remaining angle between the ray and the target.

Each chain entry:

| Field | Meaning | Default |
|---|---|---|
| Bone | The bone to rotate | |
| Fraction | Share of the *remaining* correction this bone takes. Use 1 on the last bone for exact aim | 0.25 |
| Max Angle Degrees | Limit on this bone's aiming rotation | 30 |
| Upright Weight | How strongly to cancel head tilt caused by aiming sideways | 1 |
| Smoothing Half Life | Seconds to cover half the remaining distance to the solved rotation. 0 is instant | 0 |

The upright correction twists around the line from the bone to the target, so it does
not change how close the aim is. It is applied after Max Angle and can add to it.

Each bone must be an ancestor of the next one, and the last bone must be the aim
element or an ancestor of it.

## Limb preservation

For every entry in Limbs (upper, lower, end) the node records the pose before aiming
and afterwards bends the limb so the end returns to its recorded position and rotation.
The solve starts from the recorded limb pose, so the knee keeps its original direction.
If the end is out of reach the limb straightens towards it. There is no stretching.

## Accuracy

With smoothing off, Weight 1, a last bone with Fraction 1 and no limit reached, the ray
passes through the target. Exceptions: a target very close to the character may have no
solution, and the node then points the ray's direction as near as it can.

## Not in 0.1

Automatic setup from bone names, debug drawing, preserve/stretch options, Euler
(per-axis) bone limits, aim lock, weapon handling, first person, eyes, spray.

## Later

1. Weapon: aim the muzzle, hands follow, aim down sights, recoil kick, sway and bob.
2. First person: camera-driven body, head bob, landing dip, wall collision.
3. Eyes and NPC look-at.
4. Editor tools: automatic setup, recoil pattern editor.
