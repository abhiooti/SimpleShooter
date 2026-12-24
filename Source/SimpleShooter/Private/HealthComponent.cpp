#include "HealthComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Set here as well as in BeginPlay, so nothing reads zero health while the actor is still spawning.
	Health = MaxHealth;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleAnyDamage);
}

void UHealthComponent::Heal(float Amount)
{
	if (IsAlive() && Amount > 0.0f)
	{
		Health = FMath::Min(Health + Amount, MaxHealth);
	}
}

void UHealthComponent::HandleAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!IsAlive() || Damage <= 0.0f)
	{
		return;
	}

	Health = FMath::Max(Health - Damage, 0.0f);
	OnDamaged.Broadcast(Damage, InstigatedBy);

	if (!IsAlive())
	{
		OnDied.Broadcast(GetOwner(), InstigatedBy);
	}
}
