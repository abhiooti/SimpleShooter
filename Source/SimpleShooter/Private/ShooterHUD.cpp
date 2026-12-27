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

namespace
{
	const FLinearColor Pale(0.92f, 0.94f, 0.9f, 1.0f);
	const FLinearColor Quiet(0.62f, 0.64f, 0.61f, 1.0f); // for small words. Not see-through, or their own shadow makes them muddy
	const FLinearColor Alarm(0.95f, 0.13f, 0.07f, 1.0f);
	constexpr float Edge = 52.0f; // from the border of the screen, for one that is 1080 pixels high
	constexpr float LowHealth = 0.3f;
	constexpr int32 HealthParts = 8;
	constexpr int32 FewRounds = 6;
	constexpr int32 HurtSteps = 22;
}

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
		DrawHealth(*Player, *Director);
		DrawAmmo(*Player, *Director);
		DrawMatch(*GameMode, *Director);
	}

	// AddUnique makes this safe to repeat, and it keeps working if the player gets a new pawn.
	Player->GetWeapon()->OnHitTarget.AddUniqueDynamic(this, &AShooterHUD::HandleHitTarget);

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

	for (const bool bShadow : { true, false }) // white alone is lost against the sky
	{
		const FLinearColor Color = bShadow ? FLinearColor(0.0f, 0.0f, 0.0f, 0.5f) : FLinearColor(1.0f, 1.0f, 1.0f, 0.9f);
		const float Thick = bShadow ? 4.0f : 2.0f;
		DrawLine(CenterX - Gap - Length, CenterY, CenterX - Gap, CenterY, Color, Thick);
		DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Length, CenterY, Color, Thick);
		DrawLine(CenterX, CenterY - Gap - Length, CenterX, CenterY - Gap, Color, Thick);
		DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Length, Color, Thick);
	}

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

void AShooterHUD::DrawHealth(const AShooterCharacter& Player, const ACinematicDirector& Director)
{
	const float Unit = Canvas->ClipY / 1080.0f;
	const float Seconds = GetWorld()->GetDeltaSeconds();
	const float Health = Player.GetHealth()->GetHealthPercent();
	const float Lost = LastHealth - Health;
	Hurt = Lost > 0.0f ? FMath::Min(Hurt + 0.35f + Lost * 3.0f, 1.0f) : FMath::FInterpTo(Hurt, 0.0f, Seconds, 2.4f);
	SlowHealth = FMath::Max(FMath::FInterpConstantTo(SlowHealth, Health, Seconds, 0.3f), Health);
	LastHealth = Health;

	const bool bLow = Health <= LowHealth;
	const float Beat = bLow ? 0.75f + 0.25f * FMath::Sin(static_cast<float>(GetWorld()->GetTimeSeconds()) * 8.0f) : 1.0f;
	DrawHurt(FMath::Max(Hurt, bLow ? 0.45f * Beat : 0.0f));

	const FLinearColor Color = bLow ? Alarm : Pale;
	const float Left = Edge * Unit;
	const float Bottom = Canvas->ClipY - Edge * Unit;
	Director.DrawTitle(*this, FString::FromInt(FMath::CeilToInt32(Health * 100.0f)), Color, Left, Bottom - 34.0f * Unit, 42.0f * Unit, 0.0f);

	const float Width = 34.0f * Unit;
	const float Height = 7.0f * Unit;
	for (int32 Index = 0; Index < HealthParts; ++Index)
	{
		const float X = Left + Index * (Width + 4.0f * Unit);
		const auto Fill = [&](float Share) { return Width * FMath::Clamp(Share * HealthParts - Index, 0.0f, 1.0f); };
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f), X - Unit, Bottom - Height - Unit, Width + 2.0f * Unit, Height + 2.0f * Unit);
		DrawRect(Alarm.CopyWithNewOpacity(0.7f), X, Bottom - Height, Fill(SlowHealth), Height);
		DrawRect(Color.CopyWithNewOpacity(0.95f * Beat), X, Bottom - Height, Fill(Health), Height);
	}
}

void AShooterHUD::DrawAmmo(const AShooterCharacter& Player, const ACinematicDirector& Director)
{
	const UWeaponComponent& Gun = *Player.GetWeapon();
	const float Unit = Canvas->ClipY / 1080.0f;
	const float Right = Canvas->ClipX - Edge * Unit;
	const float Bottom = Canvas->ClipY - Edge * Unit;
	const int32 Loaded = Gun.GetLoadedAmmo();
	const bool bFew = Loaded <= FewRounds;

	Director.DrawTitle(*this, FString::Printf(TEXT("/ %d"), Gun.GetReserveAmmo()), Quiet, Right, Bottom - 26.0f * Unit, 26.0f * Unit, 1.0f);
	Director.DrawTitle(*this, FString::FromInt(Loaded), bFew ? Alarm : Pale, Right - 78.0f * Unit, Bottom - 34.0f * Unit, 54.0f * Unit, 1.0f);

	const float Width = 190.0f * Unit;
	const float Height = 3.0f * Unit;
	const float Share = Gun.IsReloading() ? Gun.GetReloadShare() : static_cast<float>(Loaded) / Gun.Magazine.Capacity;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f), Right - Width, Bottom - Height, Width, Height);
	DrawRect(bFew && !Gun.IsReloading() ? Alarm : Pale, Right - Width * Share, Bottom - Height, Width * Share, Height);
	if (Gun.IsReloading() || bFew)
	{
		Director.DrawTitle(*this, Gun.IsReloading() ? TEXT("RELOADING") : (Gun.GetReserveAmmo() > 0 ? TEXT("R  RELOAD") : TEXT("LAST ROUNDS")), Pale, Right, Bottom - 76.0f * Unit, 17.0f * Unit, 1.0f);
	}
}

void AShooterHUD::DrawMatch(const AShooterGameMode& GameMode, const ACinematicDirector& Director)
{
	const float Unit = Canvas->ClipY / 1080.0f;
	const float Left = Edge * Unit;
	Director.DrawTitle(*this, FString::Printf(TEXT("WAVE %d"), GameMode.GetWave()), Pale, Left, Edge * Unit, 26.0f * Unit, 0.0f);
	Director.DrawTitle(*this, FString::Printf(TEXT("%d hostile"), GameMode.GetEnemiesLeft()), Quiet, Left, (Edge + 30.0f) * Unit, 21.0f * Unit, 0.0f);
	Director.DrawTitle(*this, FString::Printf(TEXT("%06d"), GameMode.GetScore()), Pale, Canvas->ClipX - Left, Edge * Unit, 24.0f * Unit, 1.0f);
}

void AShooterHUD::DrawHurt(float Strength)
{
	if (Strength <= 0.01f)
	{
		return;
	}
	const float Width = Canvas->ClipX;
	const float Height = Canvas->ClipY;
	const float Step = FMath::Max(FMath::RoundToFloat(Height * 0.007f), 1.0f); // whole pixels, or the seams show as stripes
	for (int32 Index = 0; Index < HurtSteps; ++Index) // thin frames inside each other, fainter towards the middle
	{
		const float Inside = Index * Step;
		const FLinearColor Color(0.3f, 0.0f, 0.0f, 0.45f * Strength * FMath::Square(1.0f - static_cast<float>(Index) / HurtSteps));
		DrawRect(Color, Inside, Inside, Width - 2.0f * Inside, Step);
		DrawRect(Color, Inside, Height - Inside - Step, Width - 2.0f * Inside, Step);
		DrawRect(Color, Inside, Inside + Step, Step, Height - 2.0f * (Inside + Step));
		DrawRect(Color, Width - Inside - Step, Inside + Step, Step, Height - 2.0f * (Inside + Step));
	}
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
