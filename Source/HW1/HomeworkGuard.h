#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HomeworkGuard.generated.h"

class UBehaviorTree;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTextRenderComponent;

enum class EHomeworkGuardState : uint8
{
    Patrol,
    Investigate,
    Chase,
    Flee
};

UCLASS()
class HW1_API AHomeworkGuard : public ACharacter
{
    GENERATED_BODY()

public:
    AHomeworkGuard();
    virtual void Tick(float DeltaSeconds) override;

    void UpdateAwarenessDisplay(EHomeworkGuardState State, const FVector& ViewLocation);
    void ApplyTorchDamage(float Amount);
    bool IsDissolving() const { return Health <= 0.0f; }
    float GetHealth() const { return Health; }

    UPROPERTY(EditAnywhere, Category="Guard")
    TObjectPtr<UBehaviorTree> BehaviorTree;

    UPROPERTY(EditAnywhere, Category="Guard|Ghost")
    TObjectPtr<UMaterialInterface> GhostMaterial;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Guard")
    TObjectPtr<UTextRenderComponent> AwarenessLabel;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GhostAppearance;

    static constexpr float MaxHealth = 100.0f;

    UPROPERTY(VisibleInstanceOnly, Category="Guard|Ghost")
    float Health = MaxHealth;

    float DissolveElapsed = 0.0f;
    EHomeworkGuardState DisplayedState = EHomeworkGuardState::Patrol;
};
