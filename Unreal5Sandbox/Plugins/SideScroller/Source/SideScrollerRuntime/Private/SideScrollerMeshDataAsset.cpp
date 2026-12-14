#include "SideScrollerMeshDataAsset.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"

bool FSideScrollerMeshData::Validate(bool bSkeletal, FString& OutError) const
{
	OutError.Reset();
    if (RelativeLocation.ContainsNaN() || RelativeRotation.ContainsNaN() ||
        (bSkeletal ? SkeletalMeshes.IsEmpty() || !StaticMeshes.IsEmpty() : StaticMeshes.IsEmpty() || !SkeletalMeshes.IsEmpty()))
    {
        OutError = TEXT("Assign exactly one mesh family matching the Pawn, with a finite relative pose.");
        return false;
    }

    TSet<FName> Names;
    auto CheckName = [&Names](FName Name) { if (Name.IsNone() || Names.Contains(Name)) return false; Names.Add(Name); return true; };
    if (bSkeletal)
    {
        const USkeletalMesh* Leader = SkeletalMeshes[0].MeshAsset.Get();
        for (const auto& Entry : SkeletalMeshes)
        {
            const USkeletalMesh* Mesh = Entry.MeshAsset.Get();
            if (!IsValid(Mesh) || !CheckName(Entry.AssetName))
            {
                OutError = TEXT("Skeletal meshes must be loaded and names must be nonempty and unique.");
                return false;
            }
            // Leader Pose needs matching bone names AND parent relationships, not merely a shared Skeleton asset.
            if (Mesh != Leader)
            {
                const auto& Bones = Mesh->GetRefSkeleton();
                const auto& LeaderBones = Leader->GetRefSkeleton();
                for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
                {
                    const int32 LeaderIndex = LeaderBones.FindBoneIndex(Bones.GetBoneName(Bone));
                    const int32 Parent = Bones.GetParentIndex(Bone);
                    if (LeaderIndex == INDEX_NONE || (Parent == INDEX_NONE && LeaderBones.GetParentIndex(LeaderIndex) != INDEX_NONE) || (Parent != INDEX_NONE &&
                        (LeaderBones.GetParentIndex(LeaderIndex) == INDEX_NONE || LeaderBones.GetBoneName(LeaderBones.GetParentIndex(LeaderIndex)) != Bones.GetBoneName(Parent))))
                    {
                        OutError = TEXT("Follower bones must match the leader's names and hierarchy.");
                        return false;
                    }
                }
            }
        }
    }
    else for (const auto& Entry : StaticMeshes)
    {
        if (!IsValid(Entry.MeshAsset.Get()) || !CheckName(Entry.AssetName))
        {
            OutError = TEXT("Static meshes must be loaded and names must be nonempty and unique.");
            return false;
        }   
    }
    return true;
}
