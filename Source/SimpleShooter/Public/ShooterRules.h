// The numbers and decisions behind the shooter, with no Unreal types.
// Keeping them here means they can be unit tested without opening the editor (see Tests/).

#pragma once

#include <algorithm>

namespace ShooterRules
{
	/** Full damage up close, fading in a straight line to MinDamage between the two ranges. */
	inline float DamageAtDistance(float BaseDamage, float MinDamage, float FalloffStart, float FalloffEnd, float Distance)
	{
		if (Distance <= FalloffStart)
		{
			return BaseDamage;
		}
		if (Distance >= FalloffEnd)
		{
			return MinDamage;
		}
		const float Alpha = (Distance - FalloffStart) / (FalloffEnd - FalloffStart);
		return BaseDamage + (MinDamage - BaseDamage) * Alpha;
	}

	/** Bullets in the gun and bullets in the bag. */
	struct Magazine
	{
		int Capacity = 30;
		int Loaded = 30;
		int Reserve = 90;
		bool bInfiniteReserve = false;

		bool TakeRound()
		{
			if (Loaded <= 0)
			{
				return false;
			}
			--Loaded;
			return true;
		}

		bool CanReload() const
		{
			return Loaded < Capacity && (bInfiniteReserve || Reserve > 0);
		}

		/** Moves only as many rounds as fit, so a partial reload never wastes ammo. */
		void Reload()
		{
			const int Missing = Capacity - Loaded;
			if (bInfiniteReserve)
			{
				Loaded = Capacity;
				return;
			}
			const int Moved = std::min(Missing, Reserve);
			Loaded += Moved;
			Reserve -= Moved;
		}

		/** Fills the bag, not the gun. Without it five waves need more bullets than there are. */
		void Resupply()
		{
			Reserve = std::max(Reserve, 3 * Capacity);
		}
	};

	/** Each shot widens the cone, and it closes again over time. Angles are in degrees. */
	struct Spread
	{
		float Min = 0.4f;
		float Max = 4.0f;
		float PerShot = 0.6f;
		float RecoveryPerSecond = 6.0f;

		/** The angle right after the last shot. */
		float AfterLastShot = 0.0f;

		/** Worked out from elapsed time, so the weapon does not need to tick. */
		float At(float SecondsSinceShot) const
		{
			return std::clamp(AfterLastShot - RecoveryPerSecond * SecondsSinceShot, Min, Max);
		}

		void AddShot(float SecondsSinceShot)
		{
			AfterLastShot = std::min(At(SecondsSinceShot) + PerShot, Max);
		}
	};

	enum class EnemyMode
	{
		Patrol,
		Chase,
		Attack,
		Search
	};

	struct EnemySenses
	{
		bool bCanSeeTarget = false;
		float DistanceToTarget = 0.0f;
		float SecondsSinceSeen = 1.0e9f;
	};

	struct EnemyTuning
	{
		/** Leaving is further out than entering, so the enemy does not flicker between modes at the edge. */
		float AttackEnterRange = 1200.0f;
		float AttackExitRange = 1500.0f;

		/** After losing sight: keep running to the last known spot, then search around it, then give up. */
		float ChaseMemorySeconds = 2.0f;
		float SearchUntilSeconds = 10.0f;
	};

	inline EnemyMode ChooseMode(EnemyMode Current, const EnemySenses& Senses, const EnemyTuning& Tuning)
	{
		if (Senses.bCanSeeTarget)
		{
			const float Range = Current == EnemyMode::Attack ? Tuning.AttackExitRange : Tuning.AttackEnterRange;
			return Senses.DistanceToTarget <= Range ? EnemyMode::Attack : EnemyMode::Chase;
		}
		if (Senses.SecondsSinceSeen < Tuning.ChaseMemorySeconds)
		{
			return EnemyMode::Chase;
		}
		if (Senses.SecondsSinceSeen < Tuning.SearchUntilSeconds)
		{
			return EnemyMode::Search;
		}
		return EnemyMode::Patrol;
	}

	/** Wave 1 has three enemies, each wave adds two, up to a limit. */
	inline int EnemiesInWave(int Wave, int Limit = 12)
	{
		return std::min(1 + 2 * std::max(Wave, 1), Limit);
	}
}
