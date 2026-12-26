#include "WeaponComponent.h"
#include "GameSounds.h"
#include "HealthComponent.h"
#include "ShotEffect.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

UWeaponComponent::UWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(FireTimer);
	GetWorld()->GetTimerManager().ClearTimer(ReloadTimer);
	Super::EndPlay(EndPlayReason);
}

void UWeaponComponent::StartFire()
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (Timers.IsTimerActive(FireTimer))
	{
		return;
	}

	// Waiting out what is left of the last shot stops fast clicking from beating the fire rate.
	const float FirstDelay = FMath::Max(SecondsBetweenShots - SecondsSinceLastShot(), 0.0f);
	Timers.SetTimer(FireTimer, this, &UWeaponComponent::FireShot, SecondsBetweenShots, true, FirstDelay);
}

void UWeaponComponent::StopFire()
{
	GetWorld()->GetTimerManager().ClearTimer(FireTimer);
}

void UWeaponComponent::Reload()
{
	if (IsReloading() || !Magazine.CanReload())
	{
		return;
	}
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UWeaponComponent::FinishReload, ReloadSeconds, false);
	GameSounds::PlayAt(this, TEXT("Reload"), GetComponentLocation(), 0.7f);
}

void UWeaponComponent::FinishReload()
{
	Magazine.Reload();
}

bool UWeaponComponent::IsReloading() const
{
	return GetWorld()->GetTimerManager().IsTimerActive(ReloadTimer);
}

float UWeaponComponent::SecondsSinceLastShot() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds() - LastShotTime);
}

float UWeaponComponent::GetSpreadDegrees() const
{
	return Spread.At(SecondsSinceLastShot()) * (bAiming ? AimSpreadMultiplier : 1.0f);
}

void UWeaponComponent::FireShot()
{
	APawn* Shooter = Cast<APawn>(GetOwner());
	if (!Shooter || !Shooter->GetController() || IsReloading())
	{
		return;
	}
	if (!Magazine.TakeRound())
	{
		Reload();
		return;
	}

	// First find what the crosshair is on, then shoot from the muzzle towards it.
	// The second trace is what stops bullets passing through a wall the gun is behind.
	const FVector Muzzle = GetComponentLocation();
	const FVector AimDirection = (FindAimPoint(*Shooter) - Muzzle).GetSafeNormal();
	const FVector ShotDirection = FMath::VRandCone(AimDirection, FMath::DegreesToRadians(GetSpreadDegrees()));
	const FVector TraceEnd = Muzzle + ShotDirection * Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponShot), false, Shooter);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, TraceEnd, ECC_Visibility, Params);

	Spread.AddShot(SecondsSinceLastShot());
	LastShotTime = GetWorld()->GetTimeSeconds();
	++ShotsFired;
	const double ShotLength = bHit ? Hit.Distance : Range;
	const FVector BarrelTip = Muzzle + ShotDirection * FMath::Min<double>(BarrelLength, ShotLength);
	AShotEffect::Spawn(*GetWorld(), BarrelTip, Muzzle + ShotDirection * ShotLength, bHit);
	static const TCHAR* ShotSounds[] = { TEXT("Shot_1"), TEXT("Shot_2"), TEXT("Shot_3") };
	GameSounds::PlayAt(this, ShotSounds[ShotsFired % UE_ARRAY_COUNT(ShotSounds)], BarrelTip, 0.6f);

	if (bHit)
	{
		DamageTarget(Hit, ShotDirection, *Shooter);
	}
}

FVector UWeaponComponent::FindAimPoint(const APawn& Shooter) const
{
	// The camera for a player, the eyes for an AI.
	FVector ViewLocation;
	FRotator ViewRotation;
	Shooter.GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewDirection = ViewRotation.Vector();

	// The third-person camera sits behind the character. Start level with the character,
	// so something between the camera and their back cannot be picked as the target.
	const double DistanceToShooter = FVector::DotProduct(Shooter.GetActorLocation() - ViewLocation, ViewDirection);
	const FVector Start = ViewLocation + ViewDirection * FMath::Max(DistanceToShooter, 0.0);
	const FVector End = Start + ViewDirection * Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponAim), false, &Shooter);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.ImpactPoint : End;
}

void UWeaponComponent::DamageTarget(const FHitResult& Hit, const FVector& ShotDirection, APawn& Shooter)
{
	AActor* Target = Hit.GetActor();
	const UHealthComponent* TargetHealth = Target ? Target->FindComponentByClass<UHealthComponent>() : nullptr;
	if (!TargetHealth || !TargetHealth->IsAlive())
	{
		return;
	}

	// Enemies do not hurt each other.
	const APawn* TargetPawn = Cast<APawn>(Target);
	if (TargetPawn && TargetPawn->IsPlayerControlled() == Shooter.IsPlayerControlled())
	{
		return;
	}

	const float Damage = ShooterRules::DamageAtDistance(BaseDamage, MinDamage, FalloffStart, FalloffEnd, Hit.Distance);
	UGameplayStatics::ApplyPointDamage(Target, Damage, ShotDirection, Hit, Shooter.GetController(), &Shooter, UDamageType::StaticClass());
	GameSounds::PlayAt(this, TEXT("Impact"), Hit.ImpactPoint, 0.8f);
	OnHitTarget.Broadcast(!TargetHealth->IsAlive());
}
