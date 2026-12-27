#include "CiraActionUnits.h"

#include "CiraRigShared.h"
#include "CiraCore/CiraAction.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraActionUnits)

namespace CiraActionPrivate
{
	static cira::KeyArrive ToCore(ECiraKeyArrive In)
	{
		return In == ECiraKeyArrive::Strike ? cira::KeyArrive::Strike
			: In == ECiraKeyArrive::Flow ? cira::KeyArrive::Flow : cira::KeyArrive::Settle;
	}

	static ECiraKeyArrive ToEngine(cira::KeyArrive In)
	{
		return In == cira::KeyArrive::Strike ? ECiraKeyArrive::Strike
			: In == cira::KeyArrive::Flow ? ECiraKeyArrive::Flow : ECiraKeyArrive::Settle;
	}
}

FRigUnit_CiraActionTimer_Execute()
{
	const bool bStarting = bPlay && !bWasPlaying;
	bWasPlaying = bPlay;
	if (bStarting)
	{
		bRunning = true;
		Clock = 0.0;
	}
	else if (bRunning)
	{
		Clock += ExecuteContext.GetDeltaTime<float>() * FMath::Max(Speed, 0.f);
	}
	if (bRunning && Clock >= Duration)
	{
		if (bLoop && bPlay && Duration > UE_KINDA_SMALL_NUMBER)
		{
			Clock = FMath::Fmod(Clock, static_cast<double>(Duration));
		}
		else
		{
			bRunning = false;
			Clock = Duration;
		}
	}
	Time = static_cast<float>(Clock);
	bActive = bRunning;
}

FRigUnit_CiraActionPath_Execute()
{
	using namespace CiraRigPrivate;

	const URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy)
	{
		return;
	}
	Weight = 0.f;
	Ahead = FCiraAhead();
	CurrentKey = NAME_None;
	bHolding = false;
	bFinished = false;
	if (!Hierarchy->Contains(Hand))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Action Path: Hand is not set or does not exist."));
		return;
	}
	const FTransform Animated = Hierarchy->GetGlobalTransform(Hand);
	Target = Animated;
	if (!bActive || Keys.IsEmpty())
	{
		return;
	}

	TArray<cira::ActionKey, TInlineAllocator<16>> Resolved;
	for (const FCiraActionKey& Key : Keys)
	{
		FTransform Place = Key.Offset * Animated;
		if (Key.bUseHitTarget && bHasHitTarget)
		{
			Place = FTransform(Animated.GetRotation(), HitTarget);
		}
		else if (Key.Space.IsValid())
		{
			if (!Hierarchy->Contains(Key.Space))
			{
				UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Action Path: a key's Space does not exist, so the key uses the animation."));
				Place = Animated;
			}
			else
			{
				Place = Key.Offset * Hierarchy->GetGlobalTransform(Key.Space);
			}
		}

		cira::ActionKey& Out = Resolved.AddDefaulted_GetRef();
		Out.Time = Key.Time;
		Out.Position = ToCore(Place.GetLocation());
		Out.Rotation = ToCore(Key.bAnimatedRotation ? Animated.GetRotation() : Place.GetRotation());
		Out.Arrive = CiraActionPrivate::ToCore(Key.Arrive);
		Out.Arc = ToCore(Key.Arc);
	}

	const cira::ActionPose Pose = cira::EvaluateAction(Resolved.GetData(), Resolved.Num(), Time);
	Target = FTransform(ToEngine(Pose.Rotation), ToEngine(Pose.Position), Animated.GetScale3D());
	Weight = 1.f;
	bFinished = Pose.bFinished;
	for (int32 Index = Pose.Key + 1; Index < Keys.Num(); ++Index)
	{
		if (Keys[Index].bUseHitTarget && bHasHitTarget)
		{
			Ahead.Point = ToEngine(Resolved[Index].Position);
			Ahead.Weight = 1.f;
			Ahead.bStriking = Index == Pose.Key + 1;
			break;
		}
	}
	if (Keys.IsValidIndex(Pose.Key))
	{
		CurrentKey = Keys[Pose.Key].Name;
		bHolding = Keys[Pose.Key].bHold;
	}

	if (bDebug)
	{
		// The whole path, sampled finely enough to show its curves.
		const double Start = Resolved[0].Time;
		const double End = Resolved.Last().Time;
		FVector Last = ToEngine(Resolved[0].Position);
		for (int32 Sample = 1; Sample <= 48; ++Sample)
		{
			const FVector Next = ToEngine(cira::EvaluateAction(Resolved.GetData(), Resolved.Num(),
				Start + (End - Start) * Sample / 48.0).Position);
			DrawDebugSegment(ExecuteContext, Last, Next, FLinearColor::Yellow);
			Last = Next;
		}
	}
}

FRigUnit_CiraReloadKeys_Execute()
{
	using namespace CiraRigPrivate;

	cira::PresetKey Preset[cira::kMaxPresetKeys];
	const int32 Count = cira::MakeReload(Preset, Duration, Bolt.IsValid());

	Keys.Reset();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const cira::PresetKey& In = Preset[Index];
		FCiraActionKey& Out = Keys.AddDefaulted_GetRef();
		Out.Time = static_cast<float>(In.Time);
		Out.Arrive = CiraActionPrivate::ToEngine(In.Arrive);
		Out.Arc = Facing.RotateVector(ToEngine(In.Arc));
		Out.bHold = In.bHold;
		Out.bAnimatedRotation = !bUseGripRotation;
		switch (In.Space)
		{
		case cira::KeySpace::Magazine:
			Out.Name = In.bHold ? TEXT("Grab") : TEXT("Insert");
			Out.Space = MagazineWell;
			Out.Offset = MagazineGrip;
			break;
		case cira::KeySpace::MagazineOut:
			Out.Name = In.Arrive == cira::KeyArrive::Flow ? TEXT("Out") : TEXT("Align");
			Out.Space = MagazineWell;
			Out.Offset = MagazineGrip;
			Out.Offset.AddToTranslation(PullOut);
			break;
		case cira::KeySpace::Pouch:
			Out.Name = TEXT("Pouch");
			Out.Space = Pouch;
			Out.Offset = PouchGrip;
			break;
		case cira::KeySpace::Bolt:
		{
			const bool bPulled = cira::Length(In.Offset) > 0.0;
			Out.Name = bPulled ? TEXT("BoltBack") : TEXT("Bolt");
			Out.Space = Bolt;
			Out.Offset = BoltGrip;
			if (bPulled)
			{
				Out.Offset.AddToTranslation(BoltPull);
			}
			break;
		}
		default:
			Out.Name = Index == 0 ? TEXT("Start") : TEXT("End");
			Out.bAnimatedRotation = true;
			break;
		}
	}
}

FRigUnit_CiraMeleeKeys_Execute()
{
	using namespace CiraRigPrivate;

	Keys.Reset();
	HitTime = 0.f;
	Duration = 0.f;
	const URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy || !Hierarchy->Contains(Chest))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Melee Keys: Chest is not set or does not exist."));
		return;
	}

	const cira::MeleeStyle CoreStyle = Style == ECiraMeleeStyle::Hook ? cira::MeleeStyle::Hook
		: Style == ECiraMeleeStyle::Overhead ? cira::MeleeStyle::Overhead
		: Style == ECiraMeleeStyle::Thrust ? cira::MeleeStyle::Thrust : cira::MeleeStyle::Jab;
	cira::PresetKey Preset[cira::kMaxPresetKeys];
	int StrikeKey = 0;
	const int32 Count = cira::MakeMelee(Preset, CoreStyle, bLeftHand ? -1.0 : 1.0, Range, WindUp, Strike, Recover, StrikeKey);

	// Offsets are given in the facing direction; bone axes can point anywhere.
	const FTransform Initial = Hierarchy->GetInitialGlobalTransform(Chest);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const cira::PresetKey& In = Preset[Index];
		FCiraActionKey& Out = Keys.AddDefaulted_GetRef();
		Out.Time = static_cast<float>(In.Time);
		Out.Arrive = CiraActionPrivate::ToEngine(In.Arrive);
		Out.Arc = Facing.RotateVector(ToEngine(In.Arc));
		if (In.Space != cira::KeySpace::Animation)
		{
			Out.Space = Chest;
			Out.Offset = FTransform(Initial.InverseTransformPosition(
				Initial.GetLocation() + Facing.RotateVector(ToEngine(In.Offset))));
		}
		Out.bUseHitTarget = In.Space == cira::KeySpace::Target;
		Out.Name = Index == 0 ? TEXT("Start") : Index == StrikeKey ? TEXT("Hit")
			: Index < StrikeKey ? TEXT("WindUp") : Index + 1 < Count ? TEXT("Follow") : TEXT("End");
	}
	HitTime = Keys[StrikeKey].Time;
	Duration = Keys.Last().Time;
}
