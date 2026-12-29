#include "SumoAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"
#include "ReferenceSkeleton.h"

void FSumoAnimInstanceProxy::PreUpdate(UAnimInstance* Instance, float Seconds)
{
	FAnimInstanceProxy::PreUpdate(Instance, Seconds);
	Bones = CastChecked<USumoAnimInstance>(Instance)->Bones;
}

bool FSumoAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& Container = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Skeleton = Container.GetReferenceSkeleton();
	for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
	{
		const int32 Index = Container.MakeMeshPoseIndex(Bone).GetInt();
		const FTransform* Change = Bones.Find(Skeleton.GetBoneName(Index));
		if (!Change)
		{
			continue;
		}
		// Bones are stored along their parent's axes, so the change has to be turned to those.
		const int32 Parent = Skeleton.GetParentIndex(Index);
		const FQuat ParentAxes = Parent == INDEX_NONE ? FQuat::Identity :
			FAnimationRuntime::GetComponentSpaceTransform(Skeleton, Skeleton.GetRefBonePose(), Parent).GetRotation();
		const FQuat ToParent = ParentAxes.Inverse();
		FTransform& Local = Output.Pose[Bone];
		Local.SetRotation((ToParent * Change->GetRotation() * ParentAxes * Local.GetRotation()).GetNormalized());
		Local.AddToTranslation(ToParent.RotateVector(Change->GetTranslation()));
		Local.SetScale3D(Local.GetScale3D() * Change->GetScale3D());
	}
	return true;
}

FAnimInstanceProxy* USumoAnimInstance::CreateAnimInstanceProxy()
{
	return new FSumoAnimInstanceProxy(this);
}
