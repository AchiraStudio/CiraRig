# CiraRig 0.3 spec

CiraRig is a set of Control Rig nodes for full-body pull, reload, melee, look,
aim and first-person view,
layered on top of existing animation.

## Conventions

- All node positions are in rig (global) space. Blueprint functions use world space.
- A "frame" or view rotation means X = forward, Y = right, Z = up.
- Angles are in degrees.
- Each node works from the incoming pose; limits are measured from that pose.
- Chains are listed parent first.

## Shared settings

**Spring** (smoothing): Enabled, Strength (frequency in Hz when undamped), Damping
(1 = no overshoot). The step is exact, so it behaves the same at any frame rate. The
first evaluation snaps to the target.

**Rotation limit**: None, SwingTwist (max twist about Z, max swing away from it) or
Euler (separate pitch, yaw and roll ranges).

**Limb**: upper, lower and end elements, with a mode:

| Mode | The limb end |
|---|---|
| Disabled | is left alone |
| Keep In Place | returns to where the incoming pose put it |
| Keep Relative To Reference | keeps its offset from the reference element |
| Pin To Reference | is pulled onto the reference element |

**Limb settings**: Min Bend Degrees and Force Min Bend (avoid snapping straight),
Allow Stretch and Lower Stretch Ratio, Twist Weight and twist limits (turn the whole
limb about its root-to-end line to help the end rotation).

## Aiming

### Cira Clamp Aim Target

Limits a target to a yaw and pitch range seen from **Space**, keeping its distance.
Past **Hysteresis Degrees** the target counts as behind, and the side already chosen
is kept. **Demo Mode** sweeps the range to preview it.

### Cira Aim Chain

Rotates a bone chain so that a ray from the aim element passes through the target.

| Input | Meaning |
|---|---|
| Aim Element, Aim Offset | Where the ray starts |
| Aim Mode | Local Axis uses Aim Axis. Reference Target uses the direction to a point in the incoming pose, so animated head turns survive |
| Bones | Per bone: Fraction of the remaining correction, Max Angle, Upright Weight, extra Limit (in Limit Frame), Smoothing |
| Limbs, Limb Settings | Restored after aiming |
| Upright Fade Degrees | Tilt correction fades out this close to straight up or down |
| Aim Lock Weight | Above 0 holds the correction from the moment the lock began |
| Weight | Blend of the whole node |

Output: **Aim Error Degrees**.

The tilt correction twists around the line from the bone to the target, so it does not
change how close the aim is. It is applied after the limits and can add to them.

With smoothing and lock off, Weight 1, a last bone with Fraction 1 and no limit
reached, the ray passes through the target. A target very close to the character may
have no solution.

### Cira Aim Eyes

Turns each eye towards a shared target within Max Angle. **Keep Eyes Focused** limits
the target so both eyes meet at one point. **Saccades** add small repeatable gaze jumps
(seed, interval, pitch and yaw size). Smoothing is applied relative to the head.

## First person

Order in the graph: raw view, then **Camera**, then **View**, with **Aim Target**
branching off the camera output.

### Cira First Person Camera

Shapes the raw view (eye position and look direction) in this order:

1. Position spring (crouching, steps). A jump over 100 units skips it.
2. Forward and up offset that ramps in while looking down.
3. Head bob from horizontal speed: up/down and pitch once per step, side and roll once
   per two steps.
4. Idle sway that fades out with speed and does not loop.
5. Landing dip, detected from the In Air flag and sized by falling speed.
6. Two sphere sweeps against walls: from the raw eye position, then from a safe point
   inside the body. The owner, its attachments and (optionally) pawns are ignored.

### Cira First Person View

1. Shares the rotation between the camera point and the wanted view over the chain.
   The last bone takes all that is left, so the view always matches.
2. Moves the chain root so the camera point reaches the wanted position, up to Max
   Body Offset.
3. Restores limbs, normally the feet.

Outputs: **Final Camera** and **Position Error**.

### Cira First Person Aim Target

Line or sphere trace along the view. Outputs the hit point, or the point at Max
Distance.

## Full-body pull

### Cira Body Pull

Solved in world space each frame:

1. **Plan.** From where the feet stand, work out how far the hips must move for the hands
   to reach with the torso's help. Low targets are met by crouching first.
2. **Body.** The root follows that plan as a spring, led by the pull's speed so it does
   not trail a steady drag. Beyond the turn dead zone it also turns.
3. **Feet.** A foot steps when its place under the body is more than Step Trigger away.
   One foot moves at a time (two with four legs), at most Max Step past the standing one.
   Cadence rises with speed. Each landing can trace the ground.
4. **Hips.** Knees bend before a leg runs out of length. A trailing foot rises onto its
   toes. Hips sway over the standing foot and move against the torso's lean.
5. **Torso.** Twist and lean are shared over the spine until the hand is within Arm
   Comfort. The chest reacts first and the lower back follows.
6. **Limbs.** Legs and pulled arms are solved exactly, last. Free arms swing.

| Stage | Meaning |
|---|---|
| Arm, Torso, Hips, Step | The furthest part of the body that is helping |

Guarantees checked by the tests, on a mannequin-sized figure on flat ground: a flat foot
never slides, a planted leg is never longer than its bones by more than 1 cm, any target
from 40 to 190 cm high within 4 m is reached, and the body comes to rest.

If the actor is moved to the walked place, the pose does not change (Apply Body Walk
relies on this).

### Cira Action Path

Moves a hand through timed keys. Each key is attached to an element and re-read every
frame, so it follows a moving weapon. An unset Space means the animated hand, which is
how a path blends in and out.

| Arrive | At the key |
|---|---|
| Settle | the hand stops |
| Flow | it passes through |
| Strike | it arrives at twice the average speed |

**Ahead** is the coming hit. Body Pull moves the hips and feet there during the wind-up
and the torso during the strike.

**Cira Reload Keys** and **Cira Melee Keys** build key lists. **Cira Action Timer** runs
the clock.

## Helpers

| Node | Purpose |
|---|---|
| Cira Smooth Toggle | Bool to eased 0..1 weight |
| Cira Adjust Limb | Bend a limb so an effector on it matches a transform |
| Cira Capture Limbs / Restore Limbs | Preserve hands or feet across other nodes |
| Cira Capture Item / Restore Item | Preserve one element across other nodes |
| Cira Spring Rotation Clamped | Smoothed rotation offset whose path stays inside its limits |

## Blueprint functions

| Function | Purpose |
|---|---|
| Get Focal Point | AI focus, player screen-centre trace, or a point ahead |
| Get Pawn View Transform | Eye position and view rotation, the input for first person |
| Apply Body Walk | Moves the pawn to where Body Pull has walked |
| Sync Control Rotation To Player View | Keep look direction after an animated camera |

## Not done

- Automatic setup from bone names. Body Pull defaults to the UE5 mannequin; elsewhere
  every bone is picked by hand.
- Pulling a foot, the hips or the head. Only hands pull the body.
- Clavicles do not move, and the pelvis turns but does not tilt.
- Steps do not avoid walls or the other leg, so sharp turns can cross the feet.
- Weapon handling and spray/recoil.
- Per-limb stretch settings (one set per node).
- Only simple debug lines, no cones or clamp overlays.
- Landings supplied by hand (they are detected from the In Air flag).
