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
	void DrawHealth(const AShooterCharacter& Player, const ACinematicDirector& Director);
	void DrawAmmo(const AShooterCharacter& Player, const ACinematicDirector& Director);
	void DrawMatch(const AShooterGameMode& GameMode, const ACinematicDirector& Director);

	/** The edges of the view turn red after a hit, and stay a little red when the player is nearly dead. */
	void DrawHurt(float Strength);
	void DrawEndScreen(const AShooterGameMode& GameMode, const ACinematicDirector& Director);
	void DrawWaveTitle(const AShooterGameMode& GameMode, const ACinematicDirector& Director);

	UFUNCTION()
	void HandleHitTarget(bool bKilled);

	double LastHitTime = -1000.0;
	bool bLastHitKilled = false;
	float LastHealth = 1.0f;
	float SlowHealth = 1.0f; // follows the health after a moment, to show how much a hit took
	float Hurt = 0.0f;       // fades out
	double EndTime = 0.0; // real time at which the end screen appeared
};
