#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SumoAnimInstance.generated.h"

// Where the bones of a model go. The game works that out in code, from the match, so there are
// no animation files. For each bone it's the change from how the model was built, along the
// model's own axes: X is its left, Y the way it faces and Z up. A bone takes the ones that hang
// on it along.
using FSumoBones = TMap<FName, FTransform>;

USTRUCT()
struct FSumoAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FSumoAnimInstanceProxy() = default;
	explicit FSumoAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float Seconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	// A copy, since bones can be worked out on another thread.
	FSumoBones Bones;
};

UCLASS(Transient)
class SUMOGAME_API USumoAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	FSumoBones Bones;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
