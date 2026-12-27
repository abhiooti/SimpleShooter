#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CinematicDirector.generated.h"

class ACharacter;
class ACineCameraActor;
class AHUD;
class UFont;
class UPointLightComponent;

/** Something that happens during a shot, such as a sound. Skipped if the player skips the film. */
struct FShotCue
{
	float At = 0.0f; // seconds into the shot
	TFunction<void()> Do;
};

/**
 * One camera move. Positions are (forward, right, up) in cm from the ground under `Around`,
 * where forward is the way it faced when the shot began. Without `Around` they are positions in the level.
 */
struct FCameraShot
{
	TWeakObjectPtr<const ACharacter> Around;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FVector LookFrom = FVector::ZeroVector;
	FVector LookTo = FVector::ZeroVector;
	float LensFrom = 35.0f; // mm. Long lenses blur the background more
	float LensTo = 35.0f;
	float Seconds = 2.0f;
	FString Title;
	FString Subtitle;
	float Speed = 1.0f;      // of the game during this shot
	bool bOrbit = false;     // swing around the target instead of moving in a straight line
	bool bAnySide = false;   // may be mirrored or filmed from another direction when something is in the way
	bool bStay = false;      // keep the camera where the target stood when the shot began, on the ground below it
	bool bTrack = false;     // with bStay: the camera stays, but turns to keep the target in the picture
	bool bFollowBody = false; // follow the hips and not the capsule, which stays behind when a body goes limp
	bool bFadeIn = false;
	bool bHold = false;      // stay on the last frame until the level restarts
	TArray<FShotCue> Cues;   // in order of time
};

/**
 * Plays film shots with a cinema camera, black bars and titles, then hands the picture back to the player.
 * Everything runs in real time, so slow motion does not slow the camera down.
 */
UCLASS(NotPlaceable)
class SIMPLESHOOTER_API ACinematicDirector : public AActor
{
	GENERATED_BODY()

public:
	ACinematicDirector();

	virtual void Tick(float DeltaSeconds) override;

	/** Replaces whatever is playing. OnFinished also runs when the player skips. */
	void Play(TArray<FCameraShot> NewShots, TFunction<void()> NewOnFinished = nullptr);

	/** Returns true if there was something to skip. */
	bool Skip();

	/** The camera is telling a story, so the player is not in control. */
	bool IsPlaying() const { return Shots.IsValidIndex(Current); }

	/** In the shot that waits for the restart, so the result can be shown. */
	bool IsHolding() const { return IsPlaying() && Shots[Current].bHold; }

	/** 0 to 1. Fades out on its own. */
	void AddShake(float Amount) { Shake = FMath::Min(Shake + Amount, 1.0f); }

	/** Bars, titles and fades, on a screen of this size. Call it from DrawHUD. */
	void Draw(AHUD& Hud, float Width, float Height) const;

	/** Words in the film font, with their middle at X, Y. Height is in pixels. With Align at 0 they start at X, and with 1 they end there. */
	void DrawTitle(AHUD& Hud, const FString& Words, const FLinearColor& Color, float X, float Y, float Height, float Align = 0.5f) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartShot(int32 Index);
	void Finish();
	void RunCues();
	void PlaceCamera(float RealSeconds);
	void PickFreeSide(const FCameraShot& Shot, const ACharacter& Around);
	int32 CountBlockedViews(const FCameraShot& Shot, const FTransform& Frame, const ACharacter& Around) const;
	void SetGameSpeed(float Speed);

	UPROPERTY()
	TObjectPtr<ACineCameraActor> Camera;

	/** A soft light beside the camera, so that faces are never lost in the dark. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Fill;

	UPROPERTY()
	TObjectPtr<UFont> Font;

	TArray<FCameraShot> Shots;
	TFunction<void()> OnFinished;
	FTransform ShotFrame;
	FVector Tracked = FVector::ZeroVector; // how far the target has moved away from the frame of a bTrack shot
	int32 Current = INDEX_NONE;
	float ShotSeconds = 0.0f;
	float FilmSeconds = 0.0f;  // since Play
	float Bars = 0.0f;         // 0 gone, 1 fully in
	float Clock = 0.0f;        // real time, for the tremor of the camera
	float Shake = 0.0f;
	int32 NextCue = 0;
	bool bChangedSpeed = false;
};
