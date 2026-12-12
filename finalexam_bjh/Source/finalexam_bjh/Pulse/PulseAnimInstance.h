#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "PulseAnimInstance.generated.h"

class UAnimSequence;
struct FPulseAnimProxy;

UCLASS()
class UPulseAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UPulseAnimInstance();

private:
	friend struct FPulseAnimProxy;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Poses;
};
