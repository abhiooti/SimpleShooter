#include "ShooterHUD.h"
#include "CinematicDirector.h"
#include "HealthComponent.h"
#include "ShooterCharacter.h"
#include "ShooterGameMode.h"
#include "WeaponComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AShooterHUD::DrawHUD()
{
	Super::DrawHUD();

	const AShooterCharacter* Player = Cast<AShooterCharacter>(GetOwningPawn());
	const AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
	if (!Canvas || !Player || !GameMode)
	{
		return;
	}

	if (const ACinematicDirector* Director = GameMode->GetDirector())
	{
		Director->Draw(*this, Canvas->ClipX, Canvas->ClipY);
		if (Director->IsHolding())
		{
			DrawEndScreen(*GameMode, *Director);
		}
		if (Director->IsPlaying())
		{
			return; // nothing else belongs in a film
		}
		DrawWaveTitle(*GameMode, *Director);
	}

	// AddUnique makes this safe to repeat, and it keeps working if the player gets a new pawn.
	Player->GetWeapon()->OnHitTarget.AddUniqueDynamic(this, &AShooterHUD::HandleHitTarget);

	DrawStatus(*Player, *GameMode);
	DrawCrosshair(*Player);
}

void AShooterHUD::DrawCrosshair(const AShooterCharacter& Player)
{
	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;

	// Turn the spread angle into pixels using the camera's field of view, so the gap shows where bullets can land.
	const float FieldOfView = PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.0f;
	const float PixelsPerTan = CenterX / FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5f));
	const float Gap = FMath::Tan(FMath::DegreesToRadians(Player.GetWeapon()->GetSpreadDegrees())) * PixelsPerTan;
	const float Length = 9.0f;

	const FLinearColor Color = FLinearColor::White;
	DrawLine(CenterX - Gap - Length, CenterY, CenterX - Gap, CenterY, Color, 2.0f);
	DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Length, CenterY, Color, 2.0f);
	DrawLine(CenterX, CenterY - Gap - Length, CenterX, CenterY - Gap, Color, 2.0f);
	DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Length, Color, 2.0f);

	if (GetWorld()->GetTimeSeconds() - LastHitTime < 0.15)
	{
		const FLinearColor MarkerColor = bLastHitKilled ? FLinearColor::Red : FLinearColor::White;
		for (const float SignX : {-1.0f, 1.0f})
		{
			for (const float SignY : {-1.0f, 1.0f})
			{
				DrawLine(CenterX + SignX * 6.0f, CenterY + SignY * 6.0f, CenterX + SignX * 14.0f, CenterY + SignY * 14.0f, MarkerColor, 2.0f);
			}
		}
	}
}

void AShooterHUD::DrawStatus(const AShooterCharacter& Player, const AShooterGameMode& GameMode)
{
	const float Margin = 40.0f;
	const float Bottom = Canvas->ClipY - Margin;

	const float HealthPercent = Player.GetHealth()->GetHealthPercent();
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), Margin, Bottom - 20.0f, 260.0f, 20.0f);
	DrawRect(HealthPercent > 0.3f ? FLinearColor::Green : FLinearColor::Red, Margin, Bottom - 20.0f, 260.0f * HealthPercent, 20.0f);

	const FString Ammo = Player.GetWeapon()->IsReloading()
		? FString(TEXT("Reloading"))
		: FString::Printf(TEXT("%d / %d"), Player.GetWeapon()->GetLoadedAmmo(), Player.GetWeapon()->GetReserveAmmo());
	DrawText(Ammo, FLinearColor::White, Canvas->ClipX - 200.0f, Bottom - 30.0f, nullptr, 1.6f);

	const FString Match = FString::Printf(TEXT("Wave %d    Enemies %d    Score %d"), GameMode.GetWave(), GameMode.GetEnemiesLeft(), GameMode.GetScore());
	DrawText(Match, FLinearColor::White, Margin, Margin, nullptr, 1.4f);
}

void AShooterHUD::DrawEndScreen(const AShooterGameMode& GameMode, const ACinematicDirector& Director)
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	EndTime = EndTime == 0.0 ? Now : EndTime;
	const float Shown = FMath::Clamp(static_cast<float>(Now - EndTime - 0.8) / 0.7f, 0.0f, 1.0f);
	const bool bWon = GameMode.GetMatchState() == EShooterMatchState::Won;
	const float Middle = Canvas->ClipX * 0.5f;
	const float Height = Canvas->ClipY;
	const FLinearColor Tint = bWon ? FLinearColor(0.3f, 0.85f, 1.0f, Shown) : FLinearColor(1.0f, 0.12f, 0.08f, Shown);
	Director.DrawTitle(*this, bWon ? TEXT("YOU SURVIVED") : TEXT("YOU DIED"), Tint, Middle, Height * 0.68f, Height * (0.12f - 0.02f * Shown));
	Director.DrawTitle(*this, FString::Printf(TEXT("Wave %d    Score %d"), GameMode.GetWave(), GameMode.GetScore()), FLinearColor(1.0f, 1.0f, 1.0f, Shown), Middle, Height * 0.765f, Height * 0.032f);
	Director.DrawTitle(*this, TEXT("Press Enter to play again"), FLinearColor(1.0f, 1.0f, 1.0f, Shown * 0.8f), Middle, Height * 0.82f, Height * 0.026f);
}

void AShooterHUD::DrawWaveTitle(const AShooterGameMode& GameMode, const ACinematicDirector& Director)
{
	const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - GameMode.GetWaveStartTime());
	const float Shown = FMath::Clamp(Age / 0.2f, 0.0f, 1.0f) * FMath::Clamp((2.6f - Age) / 0.5f, 0.0f, 1.0f);
	if (GameMode.GetWave() == 0 || Shown <= 0.0f)
	{
		return;
	}
	const float Middle = Canvas->ClipX * 0.5f;
	const float Height = Canvas->ClipY;
	const float Settle = 1.0f + 0.5f * FMath::Exp(-Age * 9.0f); // slams in large
	Director.DrawTitle(*this, FString::Printf(TEXT("WAVE %d"), GameMode.GetWave()), FLinearColor(1.0f, 0.35f, 0.15f, Shown), Middle, Height * 0.22f, Height * 0.09f * Settle);
	const float Line = Canvas->ClipX * 0.09f * Shown;
	DrawRect(FLinearColor(1.0f, 0.35f, 0.15f, Shown), Middle - Line, Height * 0.275f, Line * 2.0f, FMath::Max(Height * 0.003f, 2.0f));
}

void AShooterHUD::HandleHitTarget(bool bKilled)
{
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitKilled = bKilled;
}
