# CiraRig

Procedural look and aim nodes for Unreal Engine Control Rig. Version 0.1.

## Status

| Part | State |
|---|---|
| Solver math (`Source/CiraRig/Public/CiraCore`) | Compiled and tested with Visual Studio 2022 |
| Unreal plugin code (nodes, build files) | **Not yet compiled.** Written without an engine install, expect fixes on first build |
| In-editor behaviour | **Not yet tried** |

## Run the math tests

    powershell -ExecutionPolicy Bypass -File Tests\RunTests.ps1

## Install into a project

1. Install Unreal Engine 5.8.
2. Make a **C++** project, or add any C++ class to an existing Blueprint project.
3. Copy this folder to `<YourProject>\Plugins\CiraRig`.
4. Open the project and accept the prompt to build the plugin.

## First setup (UE5 mannequin, third person)

1. Create a Control Rig from the mannequin skeletal mesh and add it near the end of the
   Animation Blueprint.
2. In the rig, add **Cira Clamp Aim Target**, then **Cira Aim Chain**, and connect
   Result to Target.
3. On Aim Chain set **Aim Element** to `head`, and add these bones:

   | Bone | Fraction | Max Angle |
   |---|---|---|
   | pelvis | 0.15 | 20 |
   | spine_01 | 0.2 | 20 |
   | spine_03 | 0.25 | 25 |
   | spine_05 | 0.35 | 25 |
   | neck_01 | 0.5 | 35 |
   | head | 1.0 | 50 |

4. Add the legs under **Limbs**: `thigh_l, calf_l, foot_l` and `thigh_r, calf_r, foot_r`.
5. Feed a rig-space target into Clamp Aim Target.

These values are starting guesses and have not been tried in the editor. Check that
**Aim Axis** (default Y) really is the head's forward direction on your skeleton.

The legs need listing because the pelvis rotates. If you remove the pelvis from the
chain, Limbs can stay empty.

## Layout

    Source/CiraRig/Public/CiraCore/   solvers, plain C++
    Source/CiraRig/                   Control Rig nodes
    Tests/                            standalone solver tests
    Docs/Spec.md                      behaviour of each node

## License

MIT, see [LICENSE](LICENSE). Unreal Engine is not included and has its own license from
Epic Games.
