#include "WeaponComponent.h"
#include "BattleEffects.h"
#include "CharacterArt.h"
#include "GameSounds.h"
#include "HealthComponent.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FName MuzzleSocket(TEXT("Muzzle"));
	constexpr float RaiseSeconds = 0.11f;     // from a low carry to the shoulder
	constexpr float RiseSeconds = 0.22f;      // from behind low cover to over its edge
	constexpr float StaysUpSeconds = 1.3f;    // after the last shot
	constexpr float StaysOverCoverSeconds = 0.4f;
	constexpr float HardHitDamage = 20.0f;

	// The rifle seen from the right hand. It is turned a little further than the template's own socket,
	// so that the barrel points exactly ahead in the aiming animation.
	const FTransform InHand(FRotator(17.70, 81.55, 9.42), FVector(-7.012, 2.049, 0.0));
	const FVector EjectionPort(-2.5, 9.0, 10.0); // on the rifle, whose barrel points along +Y
}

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

void UWeaponComponent::AttachModel(USkeletalMeshComponent& Body)
{
	USkeletalMesh* Rifle = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Rifle || Model)
	{
		return;
	}
	Model = NewObject<USkeletalMeshComponent>(GetOwner(), TEXT("Rifle"));
	Model->SetSkeletalMeshAsset(Rifle);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetupAttachment(&Body, TEXT("hand_r"));
	Model->SetRelativeTransform(InHand);
	Model->RegisterComponent();
}

bool UWeaponComponent::IsRaised() const
{
	return bAiming || bAlert || GetWorld()->GetTimerManager().IsTimerActive(FireTimer) || SecondsSinceLastShot() < (bCrouched ? StaysOverCoverSeconds : StaysUpSeconds);
}

void UWeaponComponent::StartFire()
{
	bTriggerHeld = true;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (Timers.IsTimerActive(FireTimer))
	{
		return;
	}

	// Waiting out what is left of the last shot stops fast clicking from beating the fire rate.
	// The first shot after a run also waits until the rifle is up.
	const bool bCarriedLow = !IsRaised() && GetOwner()->GetVelocity().SizeSquared2D() > 400.0;
	const float UntilReady = IsRaised() ? 0.0f : (bCrouched ? RiseSeconds : (bCarriedLow ? RaiseSeconds : 0.0f));
	const float FirstDelay = FMath::Max(SecondsBetweenShots - SecondsSinceLastShot(), UntilReady);
	bShotDue = true;
	Timers.SetTimer(FireTimer, this, &UWeaponComponent::FireShot, SecondsBetweenShots, true, FirstDelay);
}

void UWeaponComponent::StopFire(bool bAtOnce)
{
	bTriggerHeld = false;
	if (bAtOnce || !bShotDue)
	{
		bShotDue = false;
		GetWorld()->GetTimerManager().ClearTimer(FireTimer);
	}
}

void UWeaponComponent::Reload()
{
	if (IsReloading() || !Magazine.CanReload())
	{
		return;
	}
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UWeaponComponent::FinishReload, ReloadSeconds, false);
	GameSounds::PlayAt(this, TEXT("Reload"), GetComponentLocation());
}

void UWeaponComponent::FinishReload()
{
	Magazine.Reload();
	if (bCrouched && bTriggerHeld)
	{
		GetWorld()->GetTimerManager().SetTimer(FireTimer, this, &UWeaponComponent::FireShot, SecondsBetweenShots, true, RiseSeconds); // reloading was done behind the cover
	}
}

bool UWeaponComponent::IsReloading() const
{
	return GetWorld()->GetTimerManager().IsTimerActive(ReloadTimer);
}

float UWeaponComponent::GetReloadShare() const
{
	return IsReloading() ? FMath::Clamp(GetWorld()->GetTimerManager().GetTimerElapsed(ReloadTimer) / ReloadSeconds, 0.0f, 1.0f) : 0.0f;
}

float UWeaponComponent::SecondsSinceLastShot() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds() - LastShotTime);
}

float UWeaponComponent::GetSpreadDegrees() const
{
	return Spread.At(SecondsSinceLastShot()) * (bAiming ? AimSpreadMultiplier : 1.0f) * (bCrouched ? CrouchSpreadMultiplier : 1.0f);
}

void UWeaponComponent::FireShot()
{
	if (bHeldBack)
	{
		return; // the timer tries again
	}
	bShotDue = false;
	if (!bTriggerHeld)
	{
		GetWorld()->GetTimerManager().ClearTimer(FireTimer); // this is the last one
	}

	APawn* Shooter = Cast<APawn>(GetOwner());
	if (!Shooter || !Shooter->GetController() || IsReloading())
	{
		return;
	}
	if (!Magazine.TakeRound())
	{
		if (!Magazine.CanReload())
		{
			GameSounds::PlayAt(this, TEXT("Dry"), GetComponentLocation());
			StopFire();
		}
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
	ShowShot(bHit ? Hit.ImpactPoint : TraceEnd, bHit ? &Hit : nullptr);

	if (bHit)
	{
		DamageTarget(Hit, ShotDirection, *Shooter);
	}
}

void UWeaponComponent::ShowShot(const FVector& End, const FHitResult* Hit) const
{
	// The bullet is traced from a fixed point, so that the game does not depend on the animation. What you see starts at the barrel.
	const FVector Barrel = Model ? Model->GetSocketLocation(MuzzleSocket) : GetComponentLocation();
	const FVector Along = (End - Barrel).GetSafeNormal();
	GameSounds::PlayAt(this, TEXT("Shot"), Barrel);

	ABattleEffects* Effects = ABattleEffects::Get(this);
	if (!Effects)
	{
		return;
	}
	Effects->ShowShot(Barrel, Along);
	Effects->ShowTracer(Barrel, End);
	if (Model)
	{
		const FTransform Rifle = Model->GetComponentTransform();
		Effects->ThrowCasing(Rifle.TransformPosition(EjectionPort), -Rifle.GetUnitAxis(EAxis::X), GetOwner()->GetVelocity());
	}
	if (Hit)
	{
		Effects->ShowHit(*Hit, Along);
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
	ACharacter* Victim = Cast<ACharacter>(Target);
	if (Victim && TargetHealth->IsAlive())
	{
		CharacterArt::TakeHit(*Victim, ShotDirection, Damage >= HardHitDamage);
	}
	OnHitTarget.Broadcast(!TargetHealth->IsAlive());
}
