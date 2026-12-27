// The numbers and decisions behind the shooter, with no Unreal types.
// Keeping them here means they can be unit tested without opening the editor (see Tests/).

#pragma once

#include <algorithm>
#include <cmath>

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

	/** How the player's body is held. Heights are in cm over the feet, and sideways is to the right. */
	struct Stance
	{
		float Crouch = 0.0f; // 0 stands, and 1 is all the way down
		float Duck = 0.0f;   // 1 pulls the head in, which only works while the rifle is down
		float Lean = 0.0f;   // from -1 on the left to 1 on the right

		static constexpr float StandingBarrel = 150.0f;
		static constexpr float CrouchDrop = 46.0f;
		static constexpr float LeanDrop = 8.0f;         // the legs are apart
		static constexpr float BarrelClearance = 12.0f; // over the edge of the cover

		float BarrelHeight() const { return StandingBarrel - CrouchDrop * Crouch - (Lean > 0.0f ? 19.0f : 4.0f) * std::fabs(Lean); } // the right shoulder sinks on the right and rises on the left
		float ChestHeight() const { return 132.0f - CrouchDrop * Crouch - 12.0f * Duck - LeanDrop * std::fabs(Lean); }
		float HeadHeight() const { return 168.0f - CrouchDrop * Crouch - 20.0f * Duck - (Lean > 0.0f ? 17.0f : 11.0f) * std::fabs(Lean); }

		/** The rifle is at the right shoulder, so a lean to the left has to go further for the barrel to get around a corner. */
		float HipsSide() const { return (Lean > 0.0f ? 26.0f : 44.0f) * Lean; }
		float ChestSide() const { return HipsSide() + 12.0f * Lean; }
		float HeadSide() const { return HipsSide() + (Lean > 0.0f ? 27.0f : 18.0f) * Lean; }
		float BarrelSide() const { return 17.0f + HipsSide() + 19.0f * Lean; }

		/** How far to crouch so that the barrel just clears cover of this height. All the way down if it is too high for that. */
		static float CrouchToShootOver(float CoverHeight)
		{
			const float Barrel = CoverHeight + BarrelClearance;
			return Barrel > StandingBarrel ? 1.0f : std::clamp((StandingBarrel - Barrel) / CrouchDrop, 0.0f, 1.0f);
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
