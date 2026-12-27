// Checks the engine-free rules. Build and run with Tests/CMakeLists.txt, no Unreal needed.

#include "ShooterRules.h"

#include <cmath>
#include <cstdio>

using namespace ShooterRules;

static int Failures = 0;

#define CHECK(Condition) \
	do { if (!(Condition)) { std::printf("FAILED line %d: %s\n", __LINE__, #Condition); ++Failures; } } while (false)

static bool Near(float A, float B)
{
	return std::fabs(A - B) < 0.001f;
}

static void TestDamageFalloff()
{
	CHECK(Near(DamageAtDistance(25, 10, 1500, 5000, 0), 25));
	CHECK(Near(DamageAtDistance(25, 10, 1500, 5000, 1500), 25));
	CHECK(Near(DamageAtDistance(25, 10, 1500, 5000, 3250), 17.5f));
	CHECK(Near(DamageAtDistance(25, 10, 1500, 5000, 5000), 10));
	CHECK(Near(DamageAtDistance(25, 10, 1500, 5000, 9000), 10));
	CHECK(Near(DamageAtDistance(25, 10, 1500, 1500, 1501), 10)); // equal ranges must not divide by zero
}

static void TestMagazine()
{
	Magazine Gun;
	CHECK(!Gun.CanReload()); // already full

	for (int Shot = 0; Shot < 30; ++Shot)
	{
		CHECK(Gun.TakeRound());
	}
	CHECK(!Gun.TakeRound());
	CHECK(Gun.Loaded == 0);

	Gun.Reload();
	CHECK(Gun.Loaded == 30 && Gun.Reserve == 60);

	Gun.TakeRound();
	Gun.Reload();
	CHECK(Gun.Loaded == 30 && Gun.Reserve == 59); // a partial reload costs one round

	Gun.Loaded = 5;
	Gun.Reserve = 10;
	Gun.Reload();
	CHECK(Gun.Loaded == 15 && Gun.Reserve == 0);
	CHECK(!Gun.CanReload());

	Gun.Resupply();
	CHECK(Gun.Loaded == 15 && Gun.Reserve == 90); // the bag, not the gun
	Gun.Reserve = 120;
	Gun.Resupply();
	CHECK(Gun.Reserve == 120); // never takes any away
	Gun.Reserve = 0;

	Gun.bInfiniteReserve = true;
	CHECK(Gun.CanReload());
	Gun.Reload();
	CHECK(Gun.Loaded == 30 && Gun.Reserve == 0);
}

static void TestStance()
{
	const float Barrier = 122.0f;
	const float Crate = 116.0f;

	Stance Hidden;
	Hidden.Crouch = Hidden.Duck = 1.0f;
	CHECK(Hidden.HeadHeight() + 13.0f < Crate); // nothing sticks out, not even the top of the head

	for (const float Cover : { Barrier, Crate })
	{
		Stance Over;
		Over.Crouch = Stance::CrouchToShootOver(Cover);
		CHECK(Over.BarrelHeight() > Cover);
		CHECK(Over.ChestHeight() < Cover + 5.0f); // the cover still hides most of the body
	}
	CHECK(Stance::CrouchToShootOver(200.0f) == 1.0f); // too high, so it stays down
	CHECK(Stance::CrouchToShootOver(20.0f) == 1.0f);  // too low to matter

	const float BodyRadius = 42.0f; // standing this close to a corner hides all of the body
	Stance Left, Right;
	Left.Lean = -1.0f;
	Right.Lean = 1.0f;
	CHECK(Right.BarrelSide() > BodyRadius);
	CHECK(Left.BarrelSide() < -BodyRadius);
	CHECK(Right.HeadSide() > BodyRadius && Left.HeadSide() < -BodyRadius); // so whoever shoots can be hit
}

static void TestSpread()
{
	Spread Cone;
	CHECK(Near(Cone.At(0), Cone.Min));

	Cone.AddShot(100);
	CHECK(Near(Cone.At(0), 1.0f));
	CHECK(Near(Cone.At(0.05f), 0.7f));
	CHECK(Near(Cone.At(10), Cone.Min));

	for (int Shot = 0; Shot < 50; ++Shot)
	{
		Cone.AddShot(0);
	}
	CHECK(Near(Cone.At(0), Cone.Max));
}

static void TestEnemyModes()
{
	const EnemyTuning Tuning;
	EnemySenses Senses;
	CHECK(ChooseMode(EnemyMode::Patrol, Senses, Tuning) == EnemyMode::Patrol); // never saw anyone

	Senses.bCanSeeTarget = true;
	Senses.DistanceToTarget = 2000;
	CHECK(ChooseMode(EnemyMode::Patrol, Senses, Tuning) == EnemyMode::Chase);
	Senses.DistanceToTarget = 1000;
	CHECK(ChooseMode(EnemyMode::Chase, Senses, Tuning) == EnemyMode::Attack);

	// Between the two ranges it keeps doing what it was doing.
	Senses.DistanceToTarget = 1350;
	CHECK(ChooseMode(EnemyMode::Attack, Senses, Tuning) == EnemyMode::Attack);
	CHECK(ChooseMode(EnemyMode::Chase, Senses, Tuning) == EnemyMode::Chase);

	// Out of sight: chase, then search, then give up.
	Senses.bCanSeeTarget = false;
	Senses.SecondsSinceSeen = 1;
	CHECK(ChooseMode(EnemyMode::Attack, Senses, Tuning) == EnemyMode::Chase);
	Senses.SecondsSinceSeen = 5;
	CHECK(ChooseMode(EnemyMode::Chase, Senses, Tuning) == EnemyMode::Search);
	Senses.SecondsSinceSeen = 11;
	CHECK(ChooseMode(EnemyMode::Search, Senses, Tuning) == EnemyMode::Patrol);
}

static void TestWaves()
{
	CHECK(EnemiesInWave(1) == 3);
	CHECK(EnemiesInWave(2) == 5);
	CHECK(EnemiesInWave(5) == 11);
	CHECK(EnemiesInWave(50) == 12);
	CHECK(EnemiesInWave(0) == 3);
}

int main()
{
	TestDamageFalloff();
	TestMagazine();
	TestStance();
	TestSpread();
	TestEnemyModes();
	TestWaves();

	std::printf(Failures == 0 ? "All tests passed\n" : "%d checks failed\n", Failures);
	return Failures == 0 ? 0 : 1;
}
