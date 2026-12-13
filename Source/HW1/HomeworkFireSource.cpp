#include "HomeworkFireSource.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector SafeZoneExtent(245, 245, 240);
}

AHomeworkFireSource::AHomeworkFireSource()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Static);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> BrazierMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FlameMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Brazier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Brazier"));
    Brazier->SetupAttachment(RootComponent);
    Brazier->SetMobility(EComponentMobility::Static);
    Brazier->SetStaticMesh(BrazierMesh.Object);
    Brazier->SetRelativeLocation(FVector(0, 0, 25));
    Brazier->SetRelativeScale3D(FVector(0.72, 0.72, 0.5));
    Brazier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Brazier->SetCanEverAffectNavigation(false);

    Flame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
    Flame->SetupAttachment(RootComponent);
    Flame->SetMobility(EComponentMobility::Static);
    Flame->SetStaticMesh(FlameMesh.Object);
    Flame->SetRelativeLocation(FVector(0, 0, 64));
    Flame->SetRelativeScale3D(FVector(0.46, 0.46, 0.52));
    Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flame->SetCanEverAffectNavigation(false);
    Flame->CastShadow = false;

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
    Light->SetupAttachment(RootComponent);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation(FVector(0, 0, 100));
    Light->SetLightColor(FLinearColor(1.0f, 0.49f, 0.18f));
    Light->SetAttenuationRadius(600.0f);
    Light->SetIntensity(1450.0f);

    SafeZone = CreateDefaultSubobject<UNavModifierComponent>(TEXT("SafeZone"));
    SafeZone->AreaClass = UNavArea_Null::StaticClass();
    SafeZone->FailsafeExtent = SafeZoneExtent;
}

const AHomeworkFireSource* AHomeworkFireSource::FindAt(const UWorld* World, const FVector& Location, float Padding)
{
    const FVector Extent = SafeZoneExtent + FVector(Padding, Padding, 0);
    for (TActorIterator<AHomeworkFireSource> Fire(World); Fire; ++Fire)
    {
        if (FBox::BuildAABB(Fire->GetActorLocation(), Extent).IsInsideOrOn(Location))
        {
            return *Fire;
        }
    }
    return nullptr;
}
