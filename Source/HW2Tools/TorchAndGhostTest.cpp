#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BTNode.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HomeworkCharacter.h"
#include "HomeworkFireSource.h"
#include "HomeworkGuard.h"
#include "HomeworkGuardController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    void Place(ACharacter& Character, const FVector& Location)
    {
        Character.GetCharacterMovement()->StopMovementImmediately();
        Character.SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
    }

    float ScalarParameter(UMeshComponent& Mesh, FName Name)
    {
        float Value = -1.0f;
        if (auto* Material = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0)))
        {
            Material->GetScalarParameterValue(FMaterialParameterInfo(Name), Value);
        }
        return Value;
    }

    class FCheckTorchAndGhost : public IAutomationLatentCommand
    {
    public:
        explicit FCheckTorchAndGhost(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() - Started > 35.0)
            {
                Test.AddError(FString::Printf(TEXT("Torch test timed out in phase %d"), Phase));
                return true;
            }

            UWorld* World = GEditor->PlayWorld.Get();
            APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
            auto* Player = PC ? Cast<AHomeworkCharacter>(PC->GetPawn()) : nullptr;
            if (!Player || !Player->HasActorBegunPlay()) return false;
            if (PendingRelease)
            {
                PC->InputKey(FInputKeyEventArgs::CreateSimulated(*PendingRelease, IE_Released, 0.0f));
                PendingRelease.Reset();
            }

            TActorIterator<AHomeworkGuard> Guards(World);
            if (Phase == 6 && !Guards)
            {
                Test.TestTrue(TEXT("Opacity changed before the ghost was destroyed"), bSawDissolve);
                return true;
            }
            if (!Test.TestTrue(TEXT("Ghost is present before dissolution"), !!Guards)) return true;
            AHomeworkGuard& Guard = **Guards;
            auto* Controller = Cast<AHomeworkGuardController>(Guard.GetController());
            auto* Tree = Controller ? Cast<UBehaviorTreeComponent>(Controller->GetBrainComponent()) : nullptr;
            const auto* Board = Controller ? Controller->GetBlackboardComponent() : nullptr;
            if (!Tree || !Board) return false;
            auto* Light = Player->FindComponentByClass<UPointLightComponent>();
            auto* Handle = FindObject<UStaticMeshComponent>(Player, TEXT("TorchHandle"));
            auto* Tip = FindObject<UStaticMeshComponent>(Player, TEXT("TorchTip"));
            if (!Light || !Handle || !Tip)
            {
                Test.AddError(TEXT("Missing torch components"));
                return true;
            }

            switch (Phase)
            {
            case 0:
            {
                const auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
                FNavLocation Projected;
                if (!Nav || !Nav->ProjectPointToNavigation(FVector(0, 0, 98), Projected)) break;
                int32 FireCount = 0;
                for (TActorIterator<AHomeworkFireSource> Fire(World); Fire; ++Fire)
                {
                    ++FireCount;
                    Test.TestFalse(TEXT("Recast excludes the safe zone"),
                        Nav->ProjectPointToNavigation(Fire->GetActorLocation(), Projected, FVector(15, 15, 160)));
                }
                Test.TestEqual(TEXT("Three stationary light sources"), FireCount, 3);
                const FVector A(-2200, -1240, 0);
                const FVector B(-2200, -250, 0);
                const auto* Detour = Nav->FindPathToLocationSynchronously(World, A, B, &Guard);
                Test.TestTrue(TEXT("A full path detours around the first safe zone"),
                    Detour && Detour->IsValid() && !Detour->IsPartial() && Detour->GetPathLength() > FVector::Dist(A, B) + 80);
                Test.TestFalse(TEXT("Torch starts extinguished"), Player->IsTorchLit() || Light->IsVisible());
                Test.TestTrue(TEXT("Imported torch and flame are attached to the right hand"),
                    GetNameSafe(Handle->GetStaticMesh()) == TEXT("SM_WoodenTorch")
                    && GetNameSafe(Tip->GetStaticMesh()) == TEXT("SM_WoodenTorchFlame")
                    && Handle->GetAttachParent() == Player->GetMesh()
                    && Handle->GetAttachSocketName() == TEXT("hand_r")
                    && Tip->GetAttachParent() == Handle && Light->GetAttachParent() == Handle);
                Test.TestFalse(TEXT("The flame geometry is hidden when extinguished"), Tip->IsVisible());
                Test.TestNotNull(TEXT("Existing guard keeps its state label"), Guard.FindComponentByClass<UTextRenderComponent>());
                Place(Guard, FVector(0, 0, 98));
                Place(*Player, FVector(-720, -240, 98));
                FullRange = Light->AttenuationRadius;
                FullIntensity = Light->Intensity;
                ++Phase;
                break;
            }
            case 1:
                if (Board->GetValueAsObject(AHomeworkGuardController::TargetActorKey) != Player) break;
                Test.TestTrue(TEXT("The index finger curls around the torch handle"),
                    Player->GetMesh()->GetSocketTransform(TEXT("index_02_r"), RTS_ParentBoneSpace).Rotator().Yaw < -60.0);
                Test.TestTrue(TEXT("The wrapped part of the handle rests against the right palm"),
                    FVector::Dist(Handle->GetComponentTransform().TransformPosition(FVector(0, 0, -4)),
                        Player->GetMesh()->GetSocketLocation(TEXT("middle_01_r"))) < 6.0);
                Press(*PC, EKeys::F);
                ++Phase;
                break;
            case 2:
                if (!Player->IsTorchLit() || !Tree->GetActiveNode()
                    || Tree->GetActiveNode()->GetNodeName() != TEXT("Run Away")) break;
                Test.TestTrue(TEXT("Torch lights the ghost and activates the Flee branch"),
                    Light->IsVisible() && Board->GetValueAsBool(AHomeworkGuardController::ShouldFleeKey));
                Test.TestTrue(TEXT("Light deals HP damage and changes the material"), Guard.GetHealth() < 100.0f
                    && FMath::IsNearlyEqual(ScalarParameter(*Guard.GetMesh(), TEXT("HealthFraction")), Guard.GetHealth() / 100.0f));
                Test.TestTrue(TEXT("Fuel reduces light range and intensity"), Player->GetTorchFuelFraction() < 1.0f
                    && Light->AttenuationRadius < FullRange && Light->Intensity < FullIntensity);
                Test.TestTrue(TEXT("Torch tip emits light while lit"), ScalarParameter(*Tip, TEXT("FlameStrength")) > 0.0f);
                Test.TestTrue(TEXT("The flame geometry is visible when lit"), Tip->IsVisible());
                Press(*PC, EKeys::F);
                ++Phase;
                break;
            case 3:
                if (Player->IsTorchLit()) break;
                Test.TestTrue(TEXT("Second F extinguishes both the light and its material"),
                    !Light->IsVisible() && !Tip->IsVisible() && ScalarParameter(*Tip, TEXT("FlameStrength")) == 0.0f);
                Place(*Player, FVector(-2200, -600, 98));
                Controller->StopMovement();
                Place(Guard, FVector(-1880, -750, 98));
                ProtectedSince = World->GetTimeSeconds();
                ++Phase;
                break;
            case 4:
                if (!Test.TestNull(TEXT("A nearby ghost stays outside the safe zone"),
                    AHomeworkFireSource::FindAt(World, Guard.GetActorLocation()))) return true;
                bSawFireRetreat |= Board->GetValueAsBool(AHomeworkGuardController::ShouldFleeKey)
                    && Board->GetValueAsVector(AHomeworkGuardController::FleeFromLocationKey).Equals(FVector(-2200, -750, 0));
                if (World->GetTimeSeconds() - ProtectedSince < 0.6) break;
                Test.TestNull(TEXT("The ghost drops the chase when the player reaches a fire"),
                    Board->GetValueAsObject(AHomeworkGuardController::TargetActorKey));
                Test.TestTrue(TEXT("The behavior tree chooses to retreat from the nearby fire"), bSawFireRetreat);
                Press(*PC, EKeys::E);
                ++Phase;
                break;
            case 5:
                if (Player->GetTorchFuelFraction() < 1.0f) break;
                Test.TestFalse(TEXT("E refills without switching on the torch"), Player->IsTorchLit());
                Place(Guard, FVector(0, 0, 98));
                Guard.GetCharacterMovement()->DisableMovement();
                Place(*Player, FVector(-420, -225, 98));
                Press(*PC, EKeys::F);
                ++Phase;
                break;
            case 6:
                if (Guard.IsDissolving())
                {
                    bSawDissolve |= !Guard.GetActorEnableCollision()
                        && ScalarParameter(*Guard.GetMesh(), TEXT("Dissolve")) > 0.3f;
                }
                break;
            }
            return false;
        }

    private:
        void Press(APlayerController& Player, const FKey& Key)
        {
            Player.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
            PendingRelease = Key;
        }

        FAutomationTestBase& Test;
        TOptional<FKey> PendingRelease;
        double Started = FPlatformTime::Seconds();
        double ProtectedSince = 0.0;
        float FullRange = 0.0f;
        float FullIntensity = 0.0f;
        int32 Phase = 0;
        bool bSawFireRetreat = false;
        bool bSawDissolve = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTorchAndGhostTest, "HW3.Integration.TorchAndGhost",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTorchAndGhostTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/HW2/Lvl_PatrolCourse")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCheckTorchAndGhost>(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
