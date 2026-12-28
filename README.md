# CiraRig

Procedural animation nodes for Unreal Engine Control Rig. Version 0.3.

- **Body pull**: drag a hand and the arm, torso, hips and legs join in one after the
  other. Keep pulling and the character walks.
- **Reload and melee**: hands follow a short list of keys, with presets.
- **Look, aim and first person.**

Open `Demo/index.html` in a browser to drag a figure driven by the same solver code.

## Status

| Part | State |
|---|---|
| Solver math (`Source/CiraRig/Public/CiraCore`) | Compiled and tested: 0.2 with Visual Studio 2022, 0.3 with GCC and Clang |
| Unreal plugin code (nodes, Blueprint functions, build files) | **Not yet compiled.** Written without an engine install, expect fixes on first build |
| In-editor behaviour | **Not yet tried** |

## Run the math tests

    powershell -ExecutionPolicy Bypass -File Tests\RunTests.ps1

or on Linux and Mac

    Tests/run.sh

## Install into a project

1. Install Unreal Engine 5.8.
2. Make a **C++** project, or add any C++ class to an existing Blueprint project.
3. Copy this folder to `<YourProject>\Plugins\CiraRig`.
4. Open the project and accept the prompt to build the plugin.

All bone values below are starting guesses for the UE5 mannequin that have not been
tried in the editor.

## Body pull: drag the character

Try it in the Control Rig editor first:

1. Create a Control Rig from the UE5 mannequin. Bone names are already filled in on the
   node; for another skeleton change them.
2. Add a control named `pull_r` and place it at the right hand.
3. In **Forwards Solve**: **Get Transform** of `pull_r` (Global) → **Cira Body Pull**,
   pin **Right Target**. Set **Right Weight** to 1.
4. Drag the control. Near: only the arm. Further: torso, then hips and knees. Further
   still: it steps after you.

In a game:

5. Put the rig near the end of the Animation Blueprint. Make public variables for the
   target and the weight. Convert a world position with **From World**.
6. Set the node's **Weight** to 0 while normal locomotion plays, so the node does not
   fight it.
7. To let the character really travel: add the curves `CiraWalkX`, `CiraWalkY` and
   `CiraWalkYaw` to the skeleton, so that the rig has them. In the Character's Tick call
   **Apply Body Walk** while pulling. Turn **Use Controller Rotation Yaw** off meanwhile.
   Without this the character steps back home when released.

| To make it feel | Change |
|---|---|
| Heavier | lower Body Speed and Torso Speed |
| Looser | Damping 0.7, Overlap 0.5 |
| Rooted | Allow Steps off, or a higher Step Trigger |
| Stiffer in the back | lower Max Lean and Max Twist |

To make the head follow the hand, add **Cira Aim Chain** on the neck and head after it.

## Reload

    Cira Action Timer ─ Time, Active ─┐
    Cira Reload Keys ─ Keys ──────────┴→ Cira Action Path ─ Target, Weight → Cira Body Pull (Left)

1. **Magazine Well** is the spot on the weapon where the magazine sits (a socket or null).
   It must not be the magazine, which moves with the hand.
2. Set **Pouch** and, if wanted, **Bolt**. Leave Bolt unset to skip it.
3. Place the hand with the three Grip transforms. Turn on **Loop** on the timer and
   **Debug** on the path to tune them while it plays.
4. On Body Pull set **Allow Steps** off, Max Twist and Max Lean about 10, and connect the
   right hand's own transform (read before the node) to **Right Target** with Right
   Weight 1. That locks the weapon in place.
5. For the magazine use **Cira Restore Item** after Body Pull: Reference `hand_l`, mode
   Keep Relative To Reference, Weight from **Holding**.
6. **Current Key** (Grab, Out, Pouch, Align, Insert, Bolt, BoltBack) tells you when to
   play sounds or swap ammo.

For other actions fill in **Keys** by hand: each has a time, a bone or socket it is
attached to, and how the hand arrives (Settle, Flow, Strike).

## Melee

    Cira Action Timer ─ Time, Active ─┐
    Cira Melee Keys ─ Keys ───────────┴→ Cira Action Path ─ Target, Weight, Ahead → Cira Body Pull (Right)

1. Pick a **Style**: Jab, Hook, Overhead or Thrust. Connect **Duration** to the timer.
2. Give Action Path a **Hit Target** and turn on **Has Hit Target** to land on an enemy.
   Without one it strikes at Range.
3. Connect **Ahead** to **Right Ahead**. It lets the feet and torso go early; without it
   far hits fall short.
4. On Body Pull use Body Speed 3.5, Torso Speed 7, Step Time 0.26, Min Step Time 0.14.
5. Deal damage at **Hit Time**, or when Current Key becomes `Hit`.

To turn a result into a normal animation asset, play the rig in Sequencer and bake it.
Play it from the start: the walk depends on what came before, so scrubbing backwards does
not replay it.

## Third person: look and aim

1. Create a Control Rig from the mannequin and add it near the end of the Animation
   Blueprint.
2. In **Event Blueprint Update Animation**, call **Get Focal Point** and store it in a
   variable. Pass it to a public Vector variable on the rig.
3. In the rig: that variable → **From World** → **Cira Clamp Aim Target** → **Cira Aim
   Chain**. Optionally add **Cira Aim Eyes** after it with the same target.
4. On Aim Chain set **Aim Element** to `head` and add these bones:

   | Bone | Fraction | Max Angle |
   |---|---|---|
   | pelvis | 0.15 | 20 |
   | spine_01 | 0.2 | 20 |
   | spine_03 | 0.25 | 25 |
   | spine_05 | 0.35 | 25 |
   | neck_01 | 0.5 | 35 |
   | head | 1.0 | 50 |

5. Under **Limbs** add `thigh_l, calf_l, foot_l` and `thigh_r, calf_r, foot_r`.

Check that **Aim Axis** (default Y) really is the head's forward direction.

## Third person character to true first person

The camera sits on the character's head, and the body bends so the head is exactly
where the player is looking from.

**Skeleton**

1. Add a socket named `pov` under `head`, between the eyes. Rotate it so X points
   forward and Z points up.

**Character Blueprint**

2. Attach the camera component to the mesh at socket `pov`.
3. On the camera turn **Use Pawn Control Rotation** off.
4. On the character turn **Use Controller Rotation Yaw** on.
5. Set **Base Eye Height** to the eye height above the capsule centre (about 75 for the
   mannequin).
6. If the face clips into view, lower the near clip plane. Do not hide the head bone:
   the camera is attached under it.

**Animation Blueprint**, in Event Blueprint Update Animation

7. Store **Get Pawn View Transform** (of the pawn owner) in a variable.
8. Store horizontal speed, vertical speed and Is Falling.

**Control Rig**

9. Make public variables for those four values. Give the view variable a preview
   default of location (0, 10, 165), yaw 90.
10. View variable → **From World** → **Cira First Person Camera** (Input Camera).
    Connect the speeds and the in-air flag.
11. Camera **Output Camera** → **Cira First Person View** (Desired Camera).
12. On View set **Camera Element** to the `pov` socket if it appears in the rig
    hierarchy. If not, pick `head` and copy the socket's location and rotation into
    **Camera Offset**.
13. Add bones. The last one takes whatever rotation is left:

    | Bone | Fraction | Max Angle |
    |---|---|---|
    | pelvis | 0.1 | 10 |
    | spine_01 | 0.15 | 15 |
    | spine_03 | 0.25 | 20 |
    | spine_05 | 0.3 | 20 |
    | neck_01 | 0.5 | 35 |
    | head | 1.0 | - |

14. Add both legs under **Limbs**.
15. For an aim point, connect the camera output to **Cira First Person Aim Target**.

## Layout

    Source/CiraRig/Public/CiraCore/   solvers, plain C++
    Source/CiraRig/                   Control Rig nodes and Blueprint functions
    Tests/                            standalone solver tests
    Demo/                             browser demo, built by Demo/build.sh
    Docs/Spec.md                      behaviour of each node
    Docs/FocalRigNotes.md             FocalRig summary, comparison and roadmap

## License

MIT, see [LICENSE](LICENSE). Unreal Engine is not included and has its own license from
Epic Games.
