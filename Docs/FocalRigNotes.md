# FocalRig notes and the CiraRig plan

Our own short summary of the [FocalRig documentation](https://focalrig.com/docs#/) (all 34
pages, read December 2026, version 1.10.1), next to what CiraRig does and what to build
next. CiraRig is a separate project: this is a comparison of behaviour, and no FocalRig
code was seen or used. For exact settings read the original.

## The short version

FocalRig is a paid plugin that makes characters **look and aim**. It bends an existing
animation a little so the head, eyes and gun point exactly at a target, in third or first
person. In its docs the feet are held in place or pinned to an IK target; nothing in them
describes pulling a body part, or the solver taking steps.

CiraRig's direction is **reach and pull**: a hand leads and the body follows, up to
walking. The two overlap in look, first person and helpers. FocalRig's big lead is weapon
handling and automatic setup.

## Ideas that run through all of FocalRig

- **Change the pose as little as possible.** Run near the end of the animation graph, and
  measure limits from the incoming pose, so any animation still shows through.
- **Save the hands and feet, move the body, put them back.** That is why feet do not slide.
- **Share a turn over several bones.** Each takes a fraction of what is left, within its
  own limit. The last one finishes the job.
- **Set itself up.** Placing a node scans bone names and the preview pose and fills in the
  settings. The preview should show an idle or forward-aiming pose.
- **Smooth relative to the right thing.** Smoothing a gun in world space makes it lag when
  the body turns. FocalRig lets you pick a frame that is followed at once (root, camera,
  player view, world) and smooths only the rest. AI characters need world.
- **Time from events, not timers.** Recoil reads the time of the last shot and the number
  of shots in the burst.

## Node by node

| FocalRig | What it does | CiraRig |
|---|---|---|
| Clamp Aim Target | Keeps the target in a range the body can face; does not flip sides behind the back | Has it |
| Aim Chain | Turns pelvis to head so the face points at the target, keeps the head level, keeps feet planted | Has it, no tail setup |
| Aim Eyes | Both eyes meet at the target, with small random darts | Has it |
| First Person Camera Control | Smooths the camera; adds bob, sway, landing dip, wall collision | Has it, fewer settings |
| First Person View | Bends the body so the head sits at the camera | Has it |
| First Person Aim Target | Traces from the camera to find what is aimed at | Has it |
| Adjust Three Bone Chain | Bends an arm or leg to a target without a pole vector | Has it |
| Preserve Limb / Item Placement | Keeps a hand, foot or prop in place while other nodes run | Has it as Capture + Restore |
| Smooth Toggle, Spring Interp Quaternion Clamped | On/off to a smooth weight; smoothing that never leaves its limits | Has both, no choice of smoothing frame |
| Focal point, view transform, sync rotation functions | Feed the rig from the game | Has all three |
| Quick Setup | Fills in settings from the skeleton | **Missing** |
| Aim Weapon | Points the muzzle, arms follow | **Missing** |
| Analyze Weapon | Reads muzzle, sights and stock sockets from any gun | **Missing** |
| Spray to Target / Camera, pattern editor | Repeatable burst recoil | **Missing** |
| Clamp and cone debug drawing | Shows limits in the viewport | Simple lines only |
| Not in the docs | Pull a hand: torso, hips, legs, then walking | **Cira Body Pull** |
| Reload plays your authored animation; aim is frozen meanwhile | Builds the reload motion from a few points | **Reload Keys + Action Path** |
| Not in the docs | Procedural punches and swings that land on a target | **Melee Keys + Action Path** |

## Aim Weapon in brief

The largest node, and the one worth learning from. The main parts, not in exact solve order:

1. **Start pose.** From the animation, or in first person from a fixed place before the camera.
2. **Distance.** Pull the gun back when a wall is close.
3. **Rotate** about the shoulder (third person) or eye (first person) until the muzzle
   points at the target.
4. **Aim down sights.** Slide the gun so eye, rear sight, front sight and target line up.
5. **Roll.** Level the gun, then tilt it slightly with sideways movement and turning.
6. **Clearance.** Push it forward so the stock stays out of the body.
7. **Life.** Kick after a shot, bob, idle sway, landing dip.
8. **Arms.** Move both hands with the gun, keeping whatever offset the animation gave them,
   so a hand reaching for a magazine still reaches. Shoulders follow the stock, and help
   only once the arm is almost straight.

**Aim lock** freezes the aim correction while a reload or recoil animation plays, driven by
a curve; aiming down sights fades out meanwhile.

**Weapon analysis** means one rig for every gun. Each mesh needs a `Muzzle` socket, and
optionally `FrontSights`, `RearSights` and `Stock`. Guns reaching at least 15 cm behind the
grip are held at the shoulder, others out in the hand.

**Spray** turns the shot number into an angle, either building to a maximum or read from a
drawn pattern. The gun, camera and bullet must all use the same shot number.

## How this joins our full-body IK

One graph, each step leaving the next a good pose:

    animation → Body Pull (hands, body, feet) → look (Aim Chain) → weapon aim → eyes

- **Body Pull first**, because it moves the hips and feet.
- **Look second**, with **no pelvis in the chain** while pulling, and its legs set to Keep In
  Place. Otherwise two nodes fight over the hips.
- **Weapon aim third.** The torso can be leaning after a pull or a dodge; the muzzle is
  corrected on top of it.
- During a reload, freeze the aim and let Action Path own the free hand.
- During melee, turn weapon aim off and let the strike drive the body.

## What to build next

In this order:

1. **Compile in Unreal 5.8 and fix what breaks.** Nothing here has been built in the engine
   yet, so everything below waits on this.
2. **Setup from bone names.** Find arms, legs, spine and head, and fill in every node. The
   biggest gain in ease of use.
3. **Pull anything.** Feet, hips, chest and head as well as hands.
4. **Moving shoulders.** Clavicles start to help when the arm is almost straight, before the
   torso joins. Also makes punches look better.
5. **Weapon aim**, small first version: muzzle to target, both hands follow, aim lock, kick.
6. **Weapon sockets.** Use FocalRig's idea of one rig for all guns. The same sockets can
   give Reload Keys its magazine well and bolt, so a new gun needs no key editing.
7. **Aim down sights, wall distance, body clearance.**
8. **Hit reactions and pushes.** Reuse the pull solver: a hit is a short pull on the chest,
   and a hard one makes the character step.
9. **Spray and recoil patterns**, then richer debug drawing.
