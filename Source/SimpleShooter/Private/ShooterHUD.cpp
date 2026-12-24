#include "ShooterHUD.h"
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

	// AddUnique makes this safe to repeat, and it keeps working if the player gets a new pawn.
	Player->GetWeapon()->OnHitTarget.AddUniqueDynamic(this, &AShooterHUD::HandleHitTarget);

	DrawStatus(*Player, *GameMode);
	if (GameMode->GetMatchState() == EShooterMatchState::Playing)
	{
		DrawCrosshair(*Player);
	}
	else
	{
		DrawEndScreen(*GameMode);
	}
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

void AShooterHUD::DrawEndScreen(const AShooterGameMode& GameMode)
{
	const bool bWon = GameMode.GetMatchState() == EShooterMatchState::Won;
	DrawCentered(bWon ? TEXT("You survived") : TEXT("You died"), bWon ? FLinearColor::Green : FLinearColor::Red, Canvas->ClipY * 0.4f, 3.0f);
	DrawCentered(TEXT("Press Enter to play again"), FLinearColor::White, Canvas->ClipY * 0.5f, 1.5f);
}

void AShooterHUD::DrawCentered(const FString& Text, const FLinearColor& Color, float Y, float Scale)
{
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, nullptr, Scale);
	DrawText(Text, Color, (Canvas->ClipX - Width) * 0.5f, Y, nullptr, Scale);
}

void AShooterHUD::HandleHitTarget(bool bKilled)
{
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitKilled = bKilled;
}
