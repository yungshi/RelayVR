namespace BotV3 {
#include "RelayWalkData.inl"
#include "RelayVisualUV.inl"
static FTransform Read(const float* v){
    return FTransform(FQuat(v[3],v[4],v[5],v[6]).GetNormalized(),FVector(v[0],v[1],v[2]));
}
struct FBinding {
    int Index[53];
    FTransform Bind[53];
    const FReferenceSkeleton* Source=nullptr;
    bool Good=false;
    bool Init(const FReferenceSkeleton& sk){
        if(Source==&sk)return Good;
        Source=&sk;Good=false;
        auto cs=sk.GetRefBonePose();
        for(int i=0;i<cs.Num();i++){int p=sk.GetParentIndex(i);if(p>=0)cs[i]*=cs[p];}
        for(int n=0;n<53;n++){
            Index[n]=sk.FindBoneIndex(FName(Names[n]));
            if(Index[n]<0){UE_LOG(LogTemp,Warning,TEXT("FL_V3 missing %s"),Names[n]);return false;}
            Bind[n]=cs[Index[n]];
        }
        Good=true;UE_LOG(LogTemp,Display,TEXT("FL_V3 rig=53 frames=96"));return true;
    }
    FTransform At(int n,int frame)const{
        FTransform t=Read(Frames[frame][n]);
        t.SetRotation((t.GetRotation()*Bind[n].GetRotation()).GetNormalized());
        t.SetScale3D(Bind[n].GetScale3D());
        return t;
    }
    void Put(FPose& pose,int n,const FTransform& target)const{
        int i=Index[n],p=pose.Sk.GetParentIndex(i);
        pose.Local[i]=target.GetRelativeTransform(pose.CS[p]);
        pose.Local[i].NormalizeRotation();pose.Update(i);
    }
    void Walk(FPose& pose,float phase)const{
        const float f=phase*96;const int a=FMath::FloorToInt(f)%96;
        // The pelvis and spine are siblings under Splitter in this rig.
        for(int n=0;n<53;n++){
            if(n>=6&&n<44)continue;
            FTransform t;t.Blend(At(n,a),At(n,(a+1)%96),FMath::Frac(f));
            Put(pose,n,t);
        }
        pose.Rebuild();
    }
    FQuat Grip(FPose& pose,float kick)const{
        FTransform chest=pose.CS[Index[3]];
        const FTransform original=At(3,96);
        chest.SetRotation((chest.GetRotation()*original.GetRotation().Inverse()*
            FRotator(3.*kick,0,0).Quaternion()*original.GetRotation()).GetNormalized());
        for(int n=6;n<44;n++)Put(pose,n,At(n,96).GetRelativeTransform(original)*chest);
        pose.Rebuild();
        return (chest.GetRotation()*original.GetRotation().Inverse()).GetNormalized();
    }
};
static FBinding Rig;
static UStaticMesh* MakeMesh(){
    FMeshDescription desc;FStaticMeshAttributes attr(desc);attr.Register();
    auto pos=attr.GetVertexPositions();auto normals=attr.GetVertexInstanceNormals();
    auto tangents=attr.GetVertexInstanceTangents();auto uv=attr.GetVertexInstanceUVs();uv.SetNumChannels(1);
    auto group=desc.CreatePolygonGroup();
    attr.GetPolygonGroupMaterialSlotNames()[group]=FName(TEXT("BotArt"));
    for(const auto& v:Points){auto id=desc.CreateVertex();pos[id]=FVector3f(v[0],v[1],v[2]);}
    for(int i=0;i<int(UE_ARRAY_COUNT(Indices));i+=3){
        FVertexID a(Indices[i]),b(Indices[i+1]),c(Indices[i+2]);
        FVector3f t=(pos[b]-pos[a]).GetSafeNormal();
        FVector3f n=FVector3f::CrossProduct(pos[c]-pos[a],t).GetSafeNormal();
        if(n.IsNearlyZero())continue;
        TArray<FVertexInstanceID,TInlineAllocator<3>> ids;
        int corner=i;
        const FVector2f d1(UVs[i+1][0]-UVs[i][0],UVs[i+1][1]-UVs[i][1]);
        const FVector2f d2(UVs[i+2][0]-UVs[i][0],UVs[i+2][1]-UVs[i][1]);
        const float det=d1.X*d2.Y-d1.Y*d2.X;
        if(FMath::Abs(det)>1.e-10f)t=(((pos[b]-pos[a])*d2.Y-(pos[c]-pos[a])*d1.Y)/det).GetSafeNormal();
        for(FVertexID v:{a,b,c}){
            auto id=desc.CreateVertexInstance(v);ids.Add(id);
            normals[id]=n;tangents[id]=t;uv.Set(id,0,FVector2f(UVs[corner][0],UVs[corner][1]));
            attr.GetVertexInstanceBinormalSigns()[id]=det>0?-1.f:1.f;
            ++corner;
        }
        desc.CreateTriangle(group,ids);
    }
    auto* mesh=NewObject<UStaticMesh>();
    mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr,FName(TEXT("BotArt"))));
    UStaticMesh::FBuildMeshDescriptionsParams opts;opts.bFastBuild=true;opts.bCommitMeshDescription=false;opts.bMarkPackageDirty=false;
    if(!mesh->BuildFromMeshDescriptions({&desc},opts))return nullptr;
    UE_LOG(LogTemp,Display,TEXT("FL_V3 art triangles=%d"),desc.Triangles().Num());
    return mesh;
}
}

