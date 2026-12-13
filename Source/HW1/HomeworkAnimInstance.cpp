#include "HomeworkAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "HomeworkCharacter.h"

namespace
{
    struct FTorchGripBone
    {
        FTorchGripBone(const TCHAR* Name, double Pitch, double Yaw, double Roll)
            : Name(Name), Rotation(FRotator(Pitch, Yaw, Roll).Quaternion())
        {
        }

        FName Name;
        FQuat Rotation;
    };

    // Local rotations fit Manny's arm and fingers around the wooden handle.
    const FTorchGripBone TorchGrip[] = {
        { TEXT("upperarm_r"), -57.6, 40.5, -4.8 },
        { TEXT("lowerarm_r"), 25.6, 105.3, 2.3 },
        { TEXT("hand_r"), -16.7, -27.8, -114.2 },
        { TEXT("thumb_01_r"), -21.2, -30.8, 86.8 },
        { TEXT("thumb_02_r"), 9.1, -22.4, -1.4 },
        { TEXT("thumb_03_r"), 2.6, -10.5, -0.5 },
        { TEXT("index_01_r"), 2.6, -48.0, -13.0 },
        { TEXT("index_02_r"), -6.0, -76.0, 2.0 },
        { TEXT("index_03_r"), -5.1, -52.0, -1.1 },
        { TEXT("middle_01_r"), 7.9, -60.3, -25.8 },
        { TEXT("middle_02_r"), -0.3, -74.0, -7.4 },
        { TEXT("middle_03_r"), -0.5, -62.6, -7.5 },
        { TEXT("ring_01_r"), 11.8, -53.0, -22.9 },
        { TEXT("ring_02_r"), 3.6, -75.4, -3.1 },
        { TEXT("ring_03_r"), 3.9, -53.7, -3.8 },
        { TEXT("pinky_01_r"), 10.6, -38.8, -5.0 },
        { TEXT("pinky_02_r"), 7.9, -44.9, -27.0 },
        { TEXT("pinky_03_r"), 16.4, -42.6, 11.2 },
    };

    class FHomeworkAnimInstanceProxy final : public FAnimInstanceProxy
    {
    public:
        explicit FHomeworkAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

    protected:
        void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
        {
            FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
            const auto* Character = Cast<AHomeworkCharacter>(Instance->TryGetPawnOwner());
            bHoldingTorch = Character && Character->HasTorch();
        }

        bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* Root) override
        {
            if (!bHoldingTorch || !Root || Root != GetRootNode())
            {
                return false;
            }

            EvaluateAnimationNode_WithRoot(Output, Root);
            const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
            for (const FTorchGripBone& GripBone : TorchGrip)
            {
                const int32 MeshBone = Bones.GetPoseBoneIndexForBoneName(GripBone.Name);
                const auto PoseBone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshBone));
                if (PoseBone.IsValid())
                {
                    Output.Pose[PoseBone].SetRotation(GripBone.Rotation);
                }
            }
            return true;
        }

    private:
        bool bHoldingTorch = false;
    };
}

void UHomeworkAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    const AHomeworkCharacter* Character = Cast<AHomeworkCharacter>(TryGetPawnOwner());
    bIsSprinting = Character && Character->bIsSprinting;
}

FAnimInstanceProxy* UHomeworkAnimInstance::CreateAnimInstanceProxy()
{
    return new FHomeworkAnimInstanceProxy(this);
}

void UHomeworkAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
    delete InProxy;
}
