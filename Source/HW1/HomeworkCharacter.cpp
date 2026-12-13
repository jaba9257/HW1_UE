#include "HomeworkCharacter.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HomeworkFireSource.h"
#include "HomeworkGuard.h"
#include "HomeworkGuardController.h"
#include "HW1.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AISense_Hearing.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float TorchRange = 1100.0f;
    constexpr float TorchIntensity = 1200.0f;
    constexpr float TorchDamagePerSecond = 35.0f;
}

AHomeworkCharacter::AHomeworkCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> HandleMesh(
        TEXT("/Game/HW3/Torch/SM_WoodenTorch/StaticMeshes/SM_WoodenTorch.SM_WoodenTorch"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TipMesh(
        TEXT("/Game/HW3/Torch/SM_WoodenTorchFlame/StaticMeshes/SM_WoodenTorchFlame.SM_WoodenTorchFlame"));
    TorchHandle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchHandle"));
    TorchHandle->SetupAttachment(GetMesh(), TEXT("hand_r"));
    TorchHandle->SetStaticMesh(HandleMesh.Object);
    TorchHandle->SetRelativeLocationAndRotation(FVector(-10.7, 2.4, 4.0), FRotator(-6.0, 0.0, 5.0));
    TorchHandle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TorchHandle->SetCanEverAffectNavigation(false);
    TorchHandle->CastShadow = false;

    TorchTip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchTip"));
    TorchTip->SetupAttachment(TorchHandle);
    TorchTip->SetStaticMesh(TipMesh.Object);
    TorchTip->SetRelativeLocation(FVector(0, 0, 33));
    TorchTip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TorchTip->SetCanEverAffectNavigation(false);
    TorchTip->SetVisibility(false);
    TorchTip->CastShadow = false;
    TorchTip->bDisallowNanite = true;

    TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
    TorchLight->SetupAttachment(TorchHandle);
    TorchLight->SetMobility(EComponentMobility::Movable);
    TorchLight->SetRelativeLocation(FVector(0, 0, 47));
    TorchLight->SetLightColor(FLinearColor(1.0f, 0.62f, 0.30f));
    TorchLight->SetAttenuationRadius(TorchRange);
    TorchLight->SetIntensity(TorchIntensity);
    TorchLight->SetVisibility(false);
}

void AHomeworkCharacter::BeginPlay()
{
    Super::BeginPlay();
    MaxStamina = FMath::Max(1.0f, MaxStamina);
    Stamina = MaxStamina;
    SetSprinting(false);

    TorchFuel = TorchBurnDuration;
    TorchHandle->SetVisibility(HasTorch());
    if (TorchFlameMaterial)
    {
        TorchFlame = TorchTip->CreateDynamicMaterialInstance(0, TorchFlameMaterial);
    }
    OnInteraction.AddUniqueDynamic(this, &AHomeworkCharacter::RefillTorchAtFire);
    UpdateTorchVisuals();
}

void AHomeworkCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        if (ensureMsgf(SprintAction, TEXT("Assign IA_Sprint in BP_ThirdPersonCharacter")))
        {
            Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AHomeworkCharacter::StartSprint);
            Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHomeworkCharacter::StopSprint);
            Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AHomeworkCharacter::StopSprint);
        }
        if (ensureMsgf(InteractAction, TEXT("Assign IA_Interact in BP_ThirdPersonCharacter")))
        {
            Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AHomeworkCharacter::Interact);
        }
        if (TorchAction)
        {
            Input->BindAction(TorchAction, ETriggerEvent::Started, this, &AHomeworkCharacter::ToggleTorch);
        }
    }
}

void AHomeworkCharacter::SetSprinting(bool bNewSprinting)
{
    bIsSprinting = bNewSprinting;
    GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
}

void AHomeworkCharacter::StartSprint()
{
    // Exhaustion requires releasing Shift; regeneration alone never restarts sprint.
    bSprintHeld = true;
    if (!bExhaustedUntilRelease && Stamina > 0.0f
        && Stamina >= FMath::Clamp(MinimumSprintStamina, 0.0f, MaxStamina))
    {
        SetSprinting(true);
        TimeSinceSprint = 0.0f;
    }
}

void AHomeworkCharacter::StopSprint()
{
    bSprintHeld = false;
    bExhaustedUntilRelease = false;
    SetSprinting(false);
}

void AHomeworkCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Step = FMath::Max(0.0f, DeltaSeconds);
    if (bIsSprinting)
    {
        Stamina = FMath::Clamp(Stamina - FMath::Max(0.0f, StaminaDrainRate) * Step, 0.0f, MaxStamina);
        TimeSinceSprint = 0.0f;
        if (Stamina <= 0.0f)
        {
            bExhaustedUntilRelease = bSprintHeld;
            SetSprinting(false);
        }
    }
    else
    {
        // Only the portion of a frame after the delay contributes to recovery.
        const float Delay = FMath::Max(0.0f, StaminaRegenDelay);
        const float PreviousRecoveryTime = FMath::Max(0.0f, TimeSinceSprint - Delay);
        TimeSinceSprint += Step;
        const float RecoveryStep = FMath::Max(0.0f, TimeSinceSprint - Delay) - PreviousRecoveryTime;
        Stamina = FMath::Clamp(Stamina + FMath::Max(0.0f, StaminaRegenRate) * RecoveryStep, 0.0f, MaxStamina);
    }

    UpdateSprintNoise(Step);
    UpdateTorch(Step);
}

void AHomeworkCharacter::UpdateSprintNoise(float DeltaSeconds)
{
    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (!HasAuthority() || !IsPlayerControlled() || !bIsSprinting || !Movement->IsMovingOnGround()
        || GetVelocity().SizeSquared2D() < FMath::Square(300.0f))
    {
        SprintNoiseCooldown = 0.0f;
        return;
    }

    SprintNoiseCooldown -= DeltaSeconds;
    if (SprintNoiseCooldown <= 0.0f)
    {
        UAISense_Hearing::ReportNoiseEvent(this, GetActorLocation(), 1.0f, this,
            AHomeworkGuardController::SprintHearingRange, AHomeworkGuardController::SprintNoiseTag);
        SprintNoiseCooldown = 0.4f;
    }
}

void AHomeworkCharacter::UnPossessed()
{
    StopSprint();
    bTorchLit = false;
    UpdateTorchVisuals();
    Super::UnPossessed();
}

void AHomeworkCharacter::Interact()
{
    OnInteraction.Broadcast();
}

float AHomeworkCharacter::GetStaminaFraction() const
{
    return MaxStamina > 0.0f ? FMath::Clamp(Stamina / MaxStamina, 0.0f, 1.0f) : 0.0f;
}

void AHomeworkCharacter::ToggleTorch()
{
    bTorchLit = TorchAction && !bTorchLit && TorchFuel > 0.0f;
    UpdateTorchVisuals();
}

float AHomeworkCharacter::GetTorchFuelFraction() const
{
    return TorchBurnDuration > 0.0f ? FMath::Clamp(TorchFuel / TorchBurnDuration, 0.0f, 1.0f) : 0.0f;
}

void AHomeworkCharacter::UpdateTorchVisuals()
{
    const float Strength = FMath::Lerp(0.3f, 1.0f, GetTorchFuelFraction());
    TorchLight->SetAttenuationRadius(TorchRange * Strength);
    TorchLight->SetIntensity(TorchIntensity * Strength);
    TorchLight->SetVisibility(bTorchLit);
    TorchTip->SetVisibility(bTorchLit);
    if (TorchFlame)
    {
        TorchFlame->SetScalarParameterValue(TEXT("FlameStrength"), bTorchLit ? 7.0f * Strength : 0.0f);
    }
}

bool AHomeworkCharacter::IsLitByTorch(const AActor& Target) const
{
    const FVector Origin = TorchLight->GetComponentLocation();
    const FVector Destination = Target.GetActorLocation() + FVector(0, 0, 35);
    if (!bTorchLit || FVector::DistSquared(Origin, Destination) >= FMath::Square(TorchLight->AttenuationRadius))
    {
        return false;
    }

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HomeworkTorch), false, this);
    Query.AddIgnoredActor(&Target);
    return !GetWorld()->LineTraceTestByChannel(Origin, Destination, ECC_Visibility, Query);
}

void AHomeworkCharacter::UpdateTorch(float DeltaSeconds)
{
    if (!bTorchLit)
    {
        return;
    }

    const float BurnTime = FMath::Min(DeltaSeconds, TorchFuel);
    if (HasAuthority() && BurnTime > 0.0f)
    {
        for (TActorIterator<AHomeworkGuard> Guard(GetWorld()); Guard; ++Guard)
        {
            if (!Guard->IsDissolving() && IsLitByTorch(**Guard))
            {
                Guard->ApplyTorchDamage(TorchDamagePerSecond * BurnTime);
            }
        }
    }
    TorchFuel -= BurnTime;
    bTorchLit = TorchFuel > 0.0f;
    UpdateTorchVisuals();
}

void AHomeworkCharacter::RefillTorchAtFire()
{
    if (TorchAction && AHomeworkFireSource::FindAt(GetWorld(), GetActorLocation()))
    {
        TorchFuel = TorchBurnDuration;
        UpdateTorchVisuals();
    }
}
