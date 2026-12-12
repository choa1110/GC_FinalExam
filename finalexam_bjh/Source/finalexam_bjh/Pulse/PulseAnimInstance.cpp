#include "PulseAnimInstance.h"

#include "PulseCharacter.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	enum EPulsePose : int32
	{
		Idle, WalkFront, JogFront = WalkFront + 8, JumpStart = JogFront + 8,
		Fall, Land, Reload, Shutdown
	};

	void Sample(const UAnimSequence* Sequence, double Time, bool bLoop, FPoseContext& Context)
	{
		if (!Sequence)
		{
			Context.ResetToRefPose();
			return;
		}
		FAnimationPoseData Pose(Context);
		Sequence->GetAnimationPose(Pose, FAnimExtractContext(Time, true, FDeltaTimeRecord(), bLoop));
	}
}

struct FPulseAnimProxy : FAnimInstanceProxy
{
	explicit FPulseAnimProxy(UPulseAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UPulseAnimInstance* Anim = CastChecked<UPulseAnimInstance>(Instance);
		const APulseCharacter* Character = Cast<APulseCharacter>(Anim->TryGetPawnOwner());
		if (!Character)
		{
			Base = Anim->Poses[Idle];
			return;
		}

		const FVector Velocity = Character->GetVelocity();
		const FVector Local = Character->GetActorTransform().InverseTransformVectorNoScale(Velocity);
		const float Speed = Velocity.Size2D();
		const float Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
		const int32 Sector = (FMath::RoundToInt(Direction / 45.0f) + 8) % 8;
		const bool bAir = Character->GetCharacterMovement()->IsFalling();
		CrouchAlpha = FMath::FInterpConstantTo(CrouchAlpha,
			Character->bIsCrouched && !Character->IsDefeated() ? 1.0f : 0.0f, DeltaSeconds, 6.0f);

		int32 Desired = Idle;
		if (Character->IsDefeated()) Desired = Shutdown;
		else if (bAir) Desired = Velocity.Z > 115.0f ? JumpStart : Fall;
		else if (Character->IsPlayingLandingAnimation()) Desired = Land;
		else if (Speed > 18.0f) Desired = (Speed < 280.0f ? WalkFront : JogFront) + Sector;

		const UAnimSequence* Next = Anim->Poses[Desired];
		if (Next != Base)
		{
			Previous = Base;
			PreviousTime = BaseTime;
			bPreviousLoop = bBaseLoop;
			Blend = Previous ? 0.0f : 1.0f;
			BaseTime = 0.0;
			Base = Next;
		}

		bBaseLoop = Desired < JumpStart || Desired == Fall;
		float Rate = 1.0f;
		if (Desired >= WalkFront && Desired < JumpStart)
		{
			Rate = FMath::Clamp(Speed / (Desired < JogFront ? 210.0f : 460.0f), 0.45f, 1.45f);
		}
		BaseTime = Advance(Base, BaseTime, DeltaSeconds * Rate, bBaseLoop);
		PreviousTime = Advance(Previous, PreviousTime, DeltaSeconds, bPreviousLoop);
		Blend = FMath::Min(1.0f, Blend + DeltaSeconds * 9.0f);

		const bool bReload = Character->IsReloading();
		Action = Anim->Poses[Reload];
		if (bReload && Action)
		{
			ActionTime = Character->GetReloadProgress() * Action->GetPlayLength();
		}
		else
		{
			ActionTime = Advance(Action, ActionTime, DeltaSeconds * 1.2, false);
		}
		ActionWeight = FMath::FInterpTo(ActionWeight,
			Character->IsDefeated() ? 0.0f : (bReload ? 1.0f : 0.0f), DeltaSeconds, 14.0f);
		FireRecoil = bReload || Character->IsDefeated() ? 0.0f : Character->GetFireRecoilAlpha();
		AimPitch = Character->IsDefeated() ? 0.0f : FMath::Clamp(
			FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -55.0f, 55.0f)
			* FMath::Lerp(0.20f, 0.85f, Character->GetAimAlpha()) * (bReload ? 0.22f : 1.0f);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Sample(Base, BaseTime, bBaseLoop, Output);
		if (Previous && Blend < 1.0f)
		{
			FPoseContext A(Output);
			FPoseContext B(Output);
			Sample(Previous, PreviousTime, bPreviousLoop, A);
			Sample(Base, BaseTime, bBaseLoop, B);
			FAnimationPoseData Destination(Output);
			FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(A), FAnimationPoseData(B),
				1.0f - FMath::SmoothStep(0.0f, 1.0f, Blend), Destination);
		}

		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		if (CrouchAlpha > 0.0f)
		{
			ApplyCrouch(Output);
		}
		const int32 SpineMeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("spine_03"));
		const FCompactPoseBoneIndex Spine = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMeshIndex));
		if (Spine.GetInt() != INDEX_NONE && Action && ActionWeight > 0.01f)
		{
			FPoseContext ActionPose(Output);
			Sample(Action, ActionTime, false, ActionPose);
			for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				FCompactPoseBoneIndex Parent = Bone;
				while (Parent.GetInt() > Spine.GetInt())
				{
					Parent = Bones.GetParentBoneIndex(Parent);
				}
				if (Parent == Spine)
				{
					Output.Pose[Bone].BlendWith(ActionPose.Pose[Bone], ActionWeight);
				}
			}
		}

		if (Spine.GetInt() != INDEX_NONE && !FMath::IsNearlyZero(AimPitch))
		{
			FCSPose<FCompactPose> ComponentPose;
			ComponentPose.InitPose(Output.Pose);
			const FQuat ParentRotation = ComponentPose.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Spine)).GetRotation();
			const FVector LocalAxis = ParentRotation.UnrotateVector(FVector::ForwardVector);
			FTransform& Transform = Output.Pose[Spine];
			Transform.SetRotation((FQuat(LocalAxis, FMath::DegreesToRadians(AimPitch)) * Transform.GetRotation()).GetNormalized());
		}

		if (FireRecoil > 0.01f)
		{
			// Layer the shot on the weapon arms while retaining the locomotion and spine poses.
			FCSPose<FCompactPose> ComponentPose;
			ComponentPose.InitPose(Output.Pose);
			for (const TCHAR* Name : {TEXT("clavicle_l"), TEXT("clavicle_r")})
			{
				const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
				const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
				if (Bone.GetInt() != INDEX_NONE)
				{
					const FQuat Parent = ComponentPose.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Bone)).GetRotation();
					const FQuat Kick(Parent.UnrotateVector(FVector::ForwardVector), FMath::DegreesToRadians(3.5f * FireRecoil));
					FTransform& Transform = Output.Pose[Bone];
					Transform.SetRotation((Kick * Transform.GetRotation()).GetNormalized());
				}
			}
		}
		return true;
	}

private:
	void ApplyCrouch(FPoseContext& Output) const
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		FCSPose<FCompactPose> Standing;
		Standing.InitPose(Output.Pose);
		const auto FindBone = [&Bones](FName Name)
		{
			return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(Name)));
		};
		const FCompactPoseBoneIndex Pelvis = FindBone(TEXT("pelvis"));
		if (Pelvis.GetInt() == INDEX_NONE) return;

		// Manny faces +Y in mesh space. Lower the hips and keep each foot on its current stride.
		const FVector Offset = FVector(0, -9, -46) * CrouchAlpha;
		FTransform Hips = Standing.GetComponentSpaceTransform(Pelvis);
		Hips.AddToTranslation(Offset);
		Output.Pose[Pelvis] = Hips.GetRelativeTransform(Standing.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Pelvis)));
		for (FName FootName : {FName(TEXT("foot_l")), FName(TEXT("foot_r"))})
		{
			const FCompactPoseBoneIndex Foot = FindBone(FootName);
			if (Foot.GetInt() == INDEX_NONE) continue;
			const FCompactPoseBoneIndex Calf = Bones.GetParentBoneIndex(Foot);
			const FCompactPoseBoneIndex Thigh = Bones.GetParentBoneIndex(Calf);
			FTransform Upper = Standing.GetComponentSpaceTransform(Thigh);
			FTransform Lower = Standing.GetComponentSpaceTransform(Calf);
			FTransform Ankle = Standing.GetComponentSpaceTransform(Foot);
			const FVector Target = Ankle.GetLocation();
			const FVector KneeTarget = Lower.GetLocation() + FVector(0, 100, 0);
			Upper.AddToTranslation(Offset);
			Lower.AddToTranslation(Offset);
			Ankle.AddToTranslation(Offset);
			AnimationCore::SolveTwoBoneIK(Upper, Lower, Ankle, KneeTarget, Target, false, 1.0, 1.0);
			Output.Pose[Thigh] = Upper.GetRelativeTransform(Hips);
			Output.Pose[Calf] = Lower.GetRelativeTransform(Upper);
			Output.Pose[Foot] = Ankle.GetRelativeTransform(Lower);
		}
	}

	static double Advance(const UAnimSequence* Sequence, double Time, double Step, bool bLoop)
	{
		const double Length = Sequence ? Sequence->GetPlayLength() : 0.0;
		if (Length <= 0.0)
		{
			return 0.0;
		}
		return bLoop ? FMath::Fmod(Time + Step, Length) : FMath::Min(Time + Step, Length);
	}

	const UAnimSequence* Base = nullptr;
	const UAnimSequence* Previous = nullptr;
	const UAnimSequence* Action = nullptr;
	double BaseTime = 0.0;
	double PreviousTime = 0.0;
	double ActionTime = 0.0;
	float Blend = 1.0f;
	float ActionWeight = 0.0f;
	float CrouchAlpha = 0.0f;
	float AimPitch = 0.0f;
	float FireRecoil = 0.0f;
	bool bBaseLoop = true;
	bool bPreviousLoop = true;
};

UPulseAnimInstance::UPulseAnimInstance()
{
	// This native graph reads an immutable snapshot from the game thread and blends actual mannequin clips.
	RootMotionMode = ERootMotionMode::IgnoreRootMotion;
	const FString Root(TEXT("/Game/Characters/Mannequins/Anims/"));
	const auto Add = [this, &Root](const FString& Folder, const FString& Name)
	{
		const FString Path = Root + Folder + Name + TEXT(".") + Name;
		ConstructorHelpers::FObjectFinder<UAnimSequence> Asset(*Path);
		Poses.Add(Asset.Object);
	};

	Add(TEXT("Rifle/"), TEXT("MF_Rifle_Idle_ADS"));
	const TCHAR* Directions[] = {
		TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"),
		TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left")
	};
	for (const TCHAR* Gait : {TEXT("Walk"), TEXT("Jog")})
	{
		for (const TCHAR* Direction : Directions)
		{
			Add(FString::Printf(TEXT("Rifle/%s/"), Gait),
				FString::Printf(TEXT("MF_Rifle_%s_%s"), Gait, Direction));
		}
	}
	Add(TEXT("Rifle/Jump/"), TEXT("MM_Rifle_Jump_Start"));
	Add(TEXT("Rifle/Jump/"), TEXT("MM_Rifle_Jump_Fall_Loop"));
	Add(TEXT("Rifle/Jump/"), TEXT("MM_Rifle_Jump_Fall_Land"));
	Add(TEXT("Rifle/"), TEXT("MM_Rifle_Reload"));
	Add(TEXT("Death/"), TEXT("MM_Death_Back_01"));
}

FAnimInstanceProxy* UPulseAnimInstance::CreateAnimInstanceProxy() { return new FPulseAnimProxy(this); }
void UPulseAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
