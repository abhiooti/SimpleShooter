#pragma once

#include "CoreMinimal.h"
#include "ClipAnimInstance.h"
#include "ShooterAnimInstance.generated.h"

/** Chooses the soldier's and the robot's animations. It reads their components, so both use the same class. */
UCLASS(Transient)
class SIMPLESHOOTER_API UShooterAnimInstance : public UClipAnimInstance
{
	GENERATED_BODY()

public:
	UShooterAnimInstance();

protected:
	virtual void ChooseClips(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Air;

	UPROPERTY(EditAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Fire;

	UPROPERTY(EditAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Reload;

	UPROPERTY(EditAnywhere, Category = "Clips")
	TObjectPtr<UAnimSequence> Death;

	/** Forward, back, left, right. */
	UPROPERTY(EditAnywhere, Category = "Clips")
	TArray<TObjectPtr<UAnimSequence>> Moves;

private:
	int32 LastShotCount = 0;
};
