# CiraRig

Procedural look, aim and first-person nodes for Unreal Engine Control Rig. Version 0.2.

## Status

| Part | State |
|---|---|
| Solver math (`Source/CiraRig/Public/CiraCore`) | Compiled and tested with Visual Studio 2022 |
| Unreal plugin code (nodes, Blueprint functions, build files) | **Not yet compiled.** Written without an engine install, expect fixes on first build |
| In-editor behaviour | **Not yet tried** |

## Run the math tests

    powershell -ExecutionPolicy Bypass -File Tests\RunTests.ps1

## Install into a project

1. Install Unreal Engine 5.8.
2. Make a **C++** project, or add any C++ class to an existing Blueprint project.
3. Copy this folder to `<YourProject>\Plugins\CiraRig`.
4. Open the project and accept the prompt to build the plugin.

All bone values below are starting guesses for the UE5 mannequin that have not been
tried in the editor.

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
    Docs/Spec.md                      behaviour of each node

## License

MIT, see [LICENSE](LICENSE). Unreal Engine is not included and has its own license from
Epic Games.
