# CiraRig 0.2 spec

CiraRig is a set of Control Rig nodes for procedural look, aim and first-person view,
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
| Sync Control Rotation To Player View | Keep look direction after an animated camera |

## Not done

- Automatic setup from bone names. Every bone is picked by hand.
- Weapon handling and spray/recoil.
- Per-limb stretch settings (one set per node).
- Only simple debug lines, no cones or clamp overlays.
- Landings supplied by hand (they are detected from the In Air flag).
