#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ShooterHUD.generated.h"

class ACinematicDirector;
class AShooterCharacter;
class AShooterGameMode;

/** Crosshair, hit marker, health, ammo, wave and the end screen, drawn straight onto the canvas. */
UCLASS()
class SIMPLESHOOTER_API AShooterHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawCrosshair(const AShooterCharacter& Player);
	void DrawStatus(const AShooterCharacter& Player, const AShooterGameMode& GameMode);
	void DrawEndScreen(const AShooterGameMode& GameMode, const ACinematicDirector& Director);
	void DrawWaveTitle(const AShooterGameMode& GameMode, const ACinematicDirector& Director);

	UFUNCTION()
	void HandleHitTarget(bool bKilled);

	double LastHitTime = -1000.0;
	bool bLastHitKilled = false;
	double EndTime = 0.0; // real time at which the end screen appeared
};
