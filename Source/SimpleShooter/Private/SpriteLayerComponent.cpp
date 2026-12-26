#include "SpriteLayerComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

USpriteLayerComponent::USpriteLayerComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // after the camera has moved
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetUsingAbsoluteLocation(true); // the corners are given as positions in the level
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	bAffectDistanceFieldLighting = false;
}

void USpriteLayerComponent::SetUp(const TCHAR* MaterialName, int32 NewColumns, ESpriteFacing NewFacing, int32 NewLimit)
{
	SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), MaterialName, MaterialName)));
	Columns = NewColumns;
	Facing = NewFacing;
	Limit = NewLimit;
}

void USpriteLayerComponent::Add(const FSprite& Sprite)
{
	if (!GetMaterial(0))
	{
		return; // the art has not been imported yet
	}
	if (Sprites.Num() >= Limit)
	{
		Sprites.RemoveAt(0);
	}
	Sprites.Add(Sprite);
}

FVector USpriteLayerComponent::FindSun() const
{
	for (TActorIterator<ADirectionalLight> Light(GetWorld()); Light; ++Light)
	{
		return -Light->GetActorForwardVector();
	}
	return FVector::UpVector;
}

void USpriteLayerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (FSprite& Sprite : Sprites)
	{
		Move(Sprite, DeltaTime);
	}
	Sprites.RemoveAll([](const FSprite& Sprite) { return Sprite.Age >= Sprite.Life; });

	if (!Sprites.IsEmpty())
	{
		Rebuild();
	}
	else if (bDrawn)
	{
		ClearAllMeshSections();
		bDrawn = false;
	}
}

void USpriteLayerComponent::Move(FSprite& Sprite, float DeltaTime) const
{
	if (Sprite.Delay > 0.0f)
	{
		Sprite.Delay -= DeltaTime;
		return;
	}
	Sprite.Age += DeltaTime;
	Sprite.Velocity *= FMath::Exp(-Sprite.Drag * DeltaTime);
	Sprite.Velocity.Z -= Sprite.Gravity * DeltaTime;
	Sprite.At += Sprite.Velocity * DeltaTime;
	Sprite.Roll += Sprite.RollSpeed * DeltaTime;
	if (Sprite.Bounce >= 0.0 && Sprite.At.Z < Sprite.Floor && Sprite.Velocity.Z < 0.0)
	{
		Sprite.At.Z = Sprite.Floor;
		// Every spark leaves the ground at an angle of its own.
		const FVector Off = Sprite.Velocity.MirrorByVector(FVector::UpVector) * Sprite.Bounce;
		Sprite.Velocity = FMath::VRandCone(Off.GetSafeNormal(), 0.35f) * Off.Size() * FMath::FRandRange(0.6, 1.0);
	}
}

void USpriteLayerComponent::Rebuild()
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	if (SunDirection.IsZero())
	{
		SunDirection = FindSun();
	}
	const FVector Eye = Camera->GetCameraLocation();
	const FVector View = Camera->GetCameraRotation().Vector();

	// Far ones first, because the near ones are painted over them.
	TArray<TPair<double, int32>> Order;
	for (int32 Index = 0; Index < Sprites.Num(); ++Index)
	{
		const double Depth = FVector::DotProduct(Sprites[Index].At - Eye, View);
		if (Sprites[Index].Delay <= 0.0f && Depth > -200.0)
		{
			Order.Emplace(Depth, Index);
		}
	}
	Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key > B.Key; });

	const int32 Corners = Order.Num() * 4;
	TArray<FVector> Places, Normals;
	TArray<FVector2D> Now, Next, Mix, Light;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;
	Places.Reserve(Corners);
	Normals.Reserve(Corners);
	Now.Reserve(Corners);
	Next.Reserve(Corners);
	Mix.Reserve(Corners);
	Light.Reserve(Corners);
	Colors.Reserve(Corners);
	Triangles.Reserve(Order.Num() * 6);

	for (const TPair<double, int32>& Each : Order)
	{
		const FSprite& Sprite = Sprites[Each.Value];
		const float Part = FMath::Clamp(Sprite.Age / Sprite.Life, 0.0f, 1.0f);

		// The picture's own right and up in the level.
		const FVector ToEye = (Eye - Sprite.At).GetSafeNormal();
		FVector Right = FVector::CrossProduct(Sprite.Axis, -ToEye).GetSafeNormal(0.05, FVector::RightVector);
		FVector Up = FVector::CrossProduct(-ToEye, Right);
		FVector2D Size = FMath::Lerp(Sprite.Size, Sprite.EndSize, 1.0f - FMath::Square(1.0f - Part)); // swells fast at first
		FVector Middle = Sprite.At;
		if (Facing == ESpriteFacing::Upright)
		{
			Up = FVector::UpVector;
			Middle.Z += Size.Y * 0.5; // stands on its position
		}
		else if (Facing == ESpriteFacing::Flight)
		{
			Up = Sprite.Velocity.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			Right = FVector::CrossProduct(Up, ToEye).GetSafeNormal();
			Size.Y += Sprite.Velocity.Size() * Sprite.Stretch;
			Middle -= Up * Size.Y * 0.5; // the head of the streak is where the spark is
		}
		else if (Facing == ESpriteFacing::Fixed)
		{
			FMatrix Plane = FRotationMatrix::MakeFromX(Sprite.Axis);
			Right = Plane.GetUnitAxis(EAxis::Y);
			Up = Plane.GetUnitAxis(EAxis::Z);
		}
		if (Sprite.Roll != 0.0f && Facing != ESpriteFacing::Flight)
		{
			double Sine, Cosine;
			FMath::SinCos(&Sine, &Cosine, FMath::DegreesToRadians(static_cast<double>(Sprite.Roll)));
			const FVector Turned = Right * Cosine + Up * Sine;
			Up = Up * Cosine - Right * Sine;
			Right = Turned;
		}

		// How much of the sun comes from the top, the right and the left of the picture. The strips were lit from those sides.
		const double FromRight = FVector::DotProduct(SunDirection, Right) * (Sprite.bMirror ? -1.0 : 1.0);
		const FVector2D TopAndRight(FMath::Max(FVector::DotProduct(SunDirection, Up), 0.0), FMath::Max(FromRight, 0.0));
		const double FromLeft = FMath::Max(-FromRight, 0.0);

		const float Frame = FMath::Clamp(FMath::Lerp(Sprite.FirstFrame, Sprite.LastFrame, Part), 0.0f, static_cast<float>(GetFrameCount() - 1));
		const int32 This = FMath::FloorToInt32(Frame);
		const int32 After = Sprite.FirstFrame == Sprite.LastFrame ? This : FMath::Min(This + 1, GetFrameCount() - 1);

		FLinearColor Color = Sprite.Color;
		Color.A *= FMath::Clamp(Sprite.FadeIn > 0.0f ? Part / Sprite.FadeIn : 1.0f, 0.0f, 1.0f) * FMath::Clamp(Sprite.FadeOut > 0.0f ? (1.0f - Part) / Sprite.FadeOut : 1.0f, 0.0f, 1.0f);

		const int32 First = Places.Num();
		for (const FVector2D& Corner : { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) }) // from the top left, clockwise
		{
			Places.Add(Middle + Right * (Corner.X - 0.5) * Size.X + Up * (0.5 - Corner.Y) * Size.Y);
			Normals.Add(ToEye);
			const FVector2D Inside(Sprite.bMirror ? 1.0 - Corner.X : Corner.X, Corner.Y);
			Now.Add((FVector2D(This % Columns, This / Columns) + Inside) / Columns);
			Next.Add((FVector2D(After % Columns, After / Columns) + Inside) / Columns);
			Mix.Add(FVector2D(Frame - This, Sprite.Glow));
			Light.Add(FVector2D(TopAndRight.X, TopAndRight.Y - FromLeft)); // left is the negative side of right
			Colors.Add(Color);
		}
		Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}

	SetWorldLocationAndRotation(FVector::ZeroVector, FQuat::Identity);
	// Section 0 is replaced, since the number of sprites changes all the time.
	CreateMeshSection_LinearColor(0, Places, Triangles, Normals, Now, Next, Mix, Light, Colors, TArray<FProcMeshTangent>(), false, false);
	bDrawn = true;
}
