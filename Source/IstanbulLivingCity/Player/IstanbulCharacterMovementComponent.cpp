// ISTANBUL - A LIVING CITY. Original project code.

#include "Player/IstanbulCharacterMovementComponent.h"

#include "GameFramework/Character.h"
#include "Marine/IstanbulWaterVolume.h"
#include "IstanbulLivingCity.h"
#include "GameFramework/PhysicsVolume.h"

UIstanbulCharacterMovementComponent::UIstanbulCharacterMovementComponent()
{
	// Equilibrium immersion = 1 / Buoyancy (~77 % of the body under water, head above).
	Buoyancy = 1.3f;
	MaxSwimSpeed = 160.f;
	// Must be 0: any braking deceleration makes ApplyVelocityBraking snap small velocities
	// (< 10 cm/s, i.e. one frame of buoyant acceleration) to zero, so a swimmer never floats up.
	// Water friction (physics volume FluidFriction) still slows the swimmer down.
	BrakingDecelerationSwimming = 0.f;
	JumpOutOfWaterPitch = 11.25f;
	OutofWaterZ = 420.f;
}

float UIstanbulCharacterMovementComponent::ImmersionDepth() const
{
	const AIstanbulWaterVolume* Water = Cast<AIstanbulWaterVolume>(GetPhysicsVolume());
	if (Water && CharacterOwner && UpdatedComponent)
	{
		const float HalfHeight = CharacterOwner->GetSimpleCollisionHalfHeight();
		if (HalfHeight <= 0.f)
		{
			return 1.f;
		}
		const float Bottom = UpdatedComponent->GetComponentLocation().Z - HalfHeight;
		return FMath::Clamp((Water->GetSurfaceZ() - Bottom) / (2.f * HalfHeight), 0.f, 1.f);
	}
	return Super::ImmersionDepth();
}

void UIstanbulCharacterMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	// Falling or jumping into water (also after being placed in it) starts swimming immediately,
	// instead of sinking to the bottom first.
	if (GetPhysicsVolume() && GetPhysicsVolume()->bWaterVolume)
	{
		SetMovementMode(MOVE_Swimming);
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}
	Super::PhysFalling(DeltaTime, Iterations);
}
