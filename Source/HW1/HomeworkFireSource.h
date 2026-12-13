#pragma once

#include "GameFramework/Actor.h"
#include "HomeworkFireSource.generated.h"

class UNavModifierComponent;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class HW1_API AHomeworkFireSource : public AActor
{
    GENERATED_BODY()

public:
    AHomeworkFireSource();

    static const AHomeworkFireSource* FindAt(const UWorld* World, const FVector& Location, float Padding = 0.0f);

private:
    UPROPERTY(VisibleAnywhere, Category="Fire")
    TObjectPtr<UStaticMeshComponent> Brazier;

    UPROPERTY(VisibleAnywhere, Category="Fire")
    TObjectPtr<UStaticMeshComponent> Flame;

    UPROPERTY(VisibleAnywhere, Category="Fire")
    TObjectPtr<UPointLightComponent> Light;

    UPROPERTY(VisibleAnywhere, Category="Fire")
    TObjectPtr<UNavModifierComponent> SafeZone;
};
