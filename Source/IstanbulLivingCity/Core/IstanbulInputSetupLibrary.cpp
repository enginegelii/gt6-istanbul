// ISTANBUL - A LIVING CITY. Original project code.

#include "Core/IstanbulInputSetupLibrary.h"

#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "IstanbulLivingCity.h"

void UIstanbulInputSetupLibrary::ClearMappings(UInputMappingContext* Context)
{
	if (Context)
	{
		Context->Modify();
		Context->UnmapAll();
	}
}

bool UIstanbulInputSetupLibrary::AddKeyMapping(UInputMappingContext* Context, UInputAction* Action, FName KeyName,
	bool bDeadZone, bool bSwizzleYXZ, bool bNegateX, bool bNegateY, bool bScaleByDeltaTime, FVector Scalar)
{
	if (!Context || !Action)
	{
		return false;
	}

	const FKey Key(KeyName);
	if (!Key.IsValid())
	{
		UE_LOG(LogIstanbul, Error, TEXT("AddKeyMapping: invalid key '%s'"), *KeyName.ToString());
		return false;
	}

	Context->Modify();
	FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);

	if (bDeadZone)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierDeadZone>(Context));
	}
	if (bSwizzleYXZ)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}
	if (bNegateX || bNegateY)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
		Negate->bX = bNegateX;
		Negate->bY = bNegateY;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	}
	if (bScaleByDeltaTime)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierScaleByDeltaTime>(Context));
	}
	if (!Scalar.Equals(FVector::OneVector))
	{
		UInputModifierScalar* Scale = NewObject<UInputModifierScalar>(Context);
		Scale->Scalar = Scalar;
		Mapping.Modifiers.Add(Scale);
	}
	return true;
}

int32 UIstanbulInputSetupLibrary::GetMappingCount(const UInputMappingContext* Context)
{
	return Context ? Context->GetMappings().Num() : 0;
}
