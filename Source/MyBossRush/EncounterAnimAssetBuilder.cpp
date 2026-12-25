// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterAnimAssetBuilder.h"

#if WITH_EDITOR
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AbilityTreeWidget.h"
#include "AdventurerAnimInstance.h"
#include "AdventurerCharacter.h"
#include "AutoAttackComponent.h"
#include "DodgeComponent.h"
#include "EncounterArenaGate.h"
#include "EncounterHUD.h"
#include "EncounterHUDWidget.h"
#include "EncounterVendorActor.h"
#include "GearItemDefinition.h"
#include "InventoryMenuWidget.h"
#include "MyBossRushGameMode.h"
#include "ShacklesRunestoneActor.h"
#include "ShadowLaserEyeActor.h"
#include "TestEncounterBoss.h"
#include "VendorMenuWidget.h"
#include "MenuEntryWidget.h"
#include "Sound/SoundBase.h"
#include "AnimGraph/AnimGraphNode_OrientationWarping.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_LinkedAnimGraph.h"
#include "AnimGraphNode_LocalToComponentSpace.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Factories/BlendSpaceFactoryNew.h"
#include "K2Node_VariableGet.h"
#include "AnimationGraph.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "Components/Image.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Factories/AnimMontageFactory.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

namespace
{
UWidgetBlueprint* LoadOrCreateWidgetBlueprint(const FString& PackagePath, const FString& AssetName, UClass* ParentClass, bool& bOutCreated)
{
	bOutCreated = false;
	const FString FullPkg = PackagePath / AssetName;
	const FString ObjectPath = FullPkg + TEXT(".") + AssetName;
	if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Existing;
	UPackage* Package = CreatePackage(*FullPkg); Package->FullyLoad();
	UWidgetBlueprint* Result = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(ParentClass, Package, FName(*AssetName),
		BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass(), FName(TEXT("EncounterAssetBuilder"))));
	if (Result) { FAssetRegistryModule::AssetCreated(Result); bOutCreated = true; }
	return Result;
}

bool SaveAssetPackage(UObject* Asset)
{
	if (!Asset) return false;
	UPackage* Package = Asset->GetOutermost();
	Package->MarkPackageDirty();
	const FString FilePath = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.SaveFlags = SAVE_NoError;
	return UPackage::SavePackage(Package, Asset, *FilePath, SaveArgs);
}

UEdGraphPin* FindPosePin(UEdGraphNode* Node, EEdGraphPinDirection Direction, const TCHAR* NameContains = nullptr)
{
	if (!Node) return nullptr;
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin && Pin->Direction == Direction && Pin->PinType.PinCategory == TEXT("struct"))
		{
			if (!NameContains || Pin->PinName.ToString().Contains(NameContains))
			{
				return Pin;
			}
		}
	}
	return nullptr;
}

UAnimMontage* BuildMontageAsset(
	const FString& PackagePath,
	const FString& AssetName,
	USkeleton* Skeleton,
	UAnimSequence* SourceAnim,
	FName SlotName,
	float TrimStart,
	float TrimEnd,
	float BlendInTime,
	float BlendOutTime)
{
	if (!Skeleton || !SourceAnim) return nullptr;

	const FString FullPkg = PackagePath / AssetName;
	UPackage* Package = CreatePackage(*FullPkg);
	Package->FullyLoad();

	UAnimMontage* Montage = FindObject<UAnimMontage>(Package, *AssetName);
	if (!Montage)
	{
		UAnimMontageFactory* Factory = NewObject<UAnimMontageFactory>();
		Factory->TargetSkeleton = Skeleton;
		Factory->SourceAnimation = SourceAnim;
		Montage = Cast<UAnimMontage>(Factory->FactoryCreateNew(UAnimMontage::StaticClass(), Package, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
		FAssetRegistryModule::AssetCreated(Montage);
	}
	if (!Montage) return nullptr;

	Montage->SetSkeleton(Skeleton);
	Montage->SlotAnimTracks.SetNum(1);
	Montage->SlotAnimTracks[0].SlotName = SlotName;
	Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.SetNum(1);

	const float SeqLen = SourceAnim->GetPlayLength();
	const float ClampedStart = FMath::Clamp(TrimStart, 0.0f, FMath::Max(0.0f, SeqLen - 0.05f));
	const float ClampedEnd = (TrimEnd > ClampedStart) ? FMath::Min(TrimEnd, SeqLen) : SeqLen;

	FAnimSegment& Seg = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	Seg.SetAnimReference(SourceAnim);
	Seg.StartPos = 0.0f;
	Seg.AnimStartTime = ClampedStart;
	Seg.AnimEndTime = ClampedEnd;
	Seg.AnimPlayRate = 1.0f;
	Seg.LoopingCount = 1;

	const float FinalLength = FMath::Max(0.05f, ClampedEnd - ClampedStart);
	Montage->CompositeSections.Reset();
	FCompositeSection DefaultSection;
	DefaultSection.SectionName = TEXT("Default");
	DefaultSection.SetTime(0.0f);
	Montage->CompositeSections.Add(DefaultSection);

	Montage->SetCompositeLength(FinalLength);
	Montage->BlendIn.SetBlendTime(BlendInTime);
	Montage->BlendOut.SetBlendTime(BlendOutTime);
	Montage->BlendOutTriggerTime = -1.0f;
	Montage->bEnableAutoBlendOut = true;
	Montage->bEnableRootMotionTranslation = false;
	Montage->bEnableRootMotionRotation = false;

	Montage->PostEditChange();
	SaveAssetPackage(Montage);
	return Montage;
}

UAnimBlueprint* CreateOrResetAnimBlueprint(const FString& PackagePath, const FString& AssetName, USkeleton* Skeleton)
{
	if (!Skeleton) return nullptr;
	const FString FullPkg = PackagePath / AssetName;
	UPackage* Package = CreatePackage(*FullPkg);
	Package->FullyLoad();

	UAnimBlueprint* AnimBP = FindObject<UAnimBlueprint>(Package, *AssetName);
	if (!AnimBP)
	{
		UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
		Factory->TargetSkeleton = Skeleton;
		Factory->ParentClass = UAnimInstance::StaticClass();
		AnimBP = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Package, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn));
		FAssetRegistryModule::AssetCreated(AnimBP);
	}
	return AnimBP;
}

UAnimationGraph* FindMainAnimGraph(UAnimBlueprint* AnimBP)
{
	if (!AnimBP) return nullptr;
	for (UEdGraph* Graph : AnimBP->FunctionGraphs)
	{
		if (UAnimationGraph* AnimGraph = Cast<UAnimationGraph>(Graph))
		{
			return AnimGraph;
		}
	}
	return nullptr;
}

UAnimGraphNode_Root* ClearAnimGraphKeepRoot(UAnimationGraph* AnimGraph)
{
	if (!AnimGraph) return nullptr;
	UAnimGraphNode_Root* RootNode = nullptr;
	TArray<UEdGraphNode*> ToRemove;
	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		if (UAnimGraphNode_Root* Candidate = Cast<UAnimGraphNode_Root>(Node))
		{
			RootNode = Candidate;
		}
		else if (Node)
		{
			ToRemove.Add(Node);
		}
	}
	for (UEdGraphNode* Node : ToRemove)
	{
		AnimGraph->RemoveNode(Node);
	}
	if (RootNode)
	{
		RootNode->BreakAllNodeLinks();
	}
	return RootNode;
}
}
#endif // WITH_EDITOR

bool UEncounterAnimAssetBuilder::BuildSwordPreview()
{
#if WITH_EDITOR
	const FString Path = TEXT("/Game/Animations/Adventurer");
	UAnimSequence* Source = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/Retargeted/RTG_Sword_Regular_A.RTG_Sword_Regular_A"));
	if (!Source) return false;
	const FString Name = TEXT("A_OpenArc");
	if (FPackageName::DoesPackageExist(Path / Name)) return false;
	UAnimSequence* Cut = DuplicateObject<UAnimSequence>(Source, CreatePackage(*(Path / Name)), *Name);
	Cut->SetFlags(RF_Public | RF_Standalone);
	FAssetRegistryModule::AssetCreated(Cut);
	const IAnimationDataModel* Model = Source->GetDataModel();
	auto& Controller = Cut->GetController();
	const auto& Ref = Source->GetSkeleton()->GetReferenceSkeleton();
	TArray<FName> Names;
	Model->GetBoneTrackNames(Names);
	Controller.OpenBracket(FText::FromString(TEXT("Sword stance")), false);
	bool Ok = true;
	for (FName Bone : { FName("thigh_l"), FName("thigh_r"), FName("upperarm_l"), FName("spine_01") })
	{
		if (!Names.Contains(Bone)) { Ok = false; break; }
		const FString Label = Bone.ToString();
		const bool Leg = Label.StartsWith(TEXT("thigh"));
		const double Side = Label.EndsWith(TEXT("_l")) ? -1. : 1.;
		TArray<FVector> P,S;
		TArray<FQuat> R;
		for (int32 I=0; I<Model->GetNumberOfKeys(); ++I)
		{
			const FFrameNumber Frame(I);
			FTransform Local = Model->GetBoneTrackTransform(Bone, Frame);
			FTransform Parent = FTransform::Identity;
			for (int32 J=Ref.GetParentIndex(Ref.FindBoneIndex(Bone)); J>=0; J=Ref.GetParentIndex(J))
			{
				const FName N = Ref.GetBoneName(J);
				Parent = Parent * (Names.Contains(N) ? Model->GetBoneTrackTransform(N, Frame) : Ref.GetRefBonePose()[J]);
			}
			// Quinn faces +Y in mesh space. Spread from the hip and shoulder, not the wrists.
			const double T = double(I)/(Model->GetNumberOfKeys()-1);
			const double Load = FMath::Sin(PI * FMath::Min(1., T/.56));
			if (Bone == FName("spine_01"))
			{
				Local.AddToTranslation(Parent.InverseTransformVector(FVector(0,0,3.2*Load - 1.6*FMath::Sin(PI*T))));
				const FQuat Twist(FVector::UpVector, -.22*Load);
				Local.SetRotation(Parent.GetRotation().Inverse()*Twist*Parent.GetRotation()*Local.GetRotation());
			}
			else
			{
				const double Degrees = Leg ? 6. : (Side < 0 ? 19. : 5.+12.*Load);
				const FQuat Open(FVector::RightVector, FMath::DegreesToRadians(-Side*Degrees));
				Local.SetRotation(Parent.GetRotation().Inverse()*Open*Parent.GetRotation()*Local.GetRotation());
			}
			P.Add(Local.GetTranslation()); R.Add(Local.GetRotation().GetNormalized()); S.Add(Local.GetScale3D());
		}
		Ok &= Controller.SetBoneTrackKeys(Bone,P,R,S,false);
	}
	// Open the elbow first, then steer the entire chain. Keep the authored wrist and grip.
	const FName Arm("upperarm_r"), Fore("lowerarm_r"), Hand("hand_r");
	if (Ok && Names.Contains(Arm) && Names.Contains(Fore) && Names.Contains(Hand))
	{
		TArray<FVector> AP, AS, FP, FS;
		TArray<FQuat> AR, FR;
		const auto* Pose = Cut->GetDataModel();
		for (int32 I=0; I<Model->GetNumberOfKeys(); ++I)
		{
			const FFrameNumber Frame(I);
			FTransform Parent = FTransform::Identity;
			for (int32 J=Ref.GetParentIndex(Ref.FindBoneIndex(Arm)); J>=0; J=Ref.GetParentIndex(J))
			{
				const FName N = Ref.GetBoneName(J);
				Parent = Parent * (Names.Contains(N) ? Pose->GetBoneTrackTransform(N, Frame) : Ref.GetRefBonePose()[J]);
			}
			FTransform A = Model->GetBoneTrackTransform(Arm, Frame);
			FTransform F = Model->GetBoneTrackTransform(Fore, Frame);
			const FVector Wrist = Model->GetBoneTrackTransform(Hand, Frame).GetTranslation();
			const double T = double(I)/(Model->GetNumberOfKeys()-1);
			const double Weight = FMath::SmoothStep(0., .28, T) * (1.-FMath::SmoothStep(.76, 1., T));
			const double Sweep = FMath::SmoothStep(.34, .78, T);
			const FVector Upper = F.GetTranslation();
			const FVector Lower = F.TransformVector(Wrist);
			const FQuat Extend = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(
				Lower.GetSafeNormal(), Upper.GetSafeNormal()), Weight * (.48 + .34*Sweep));
			F.SetRotation((Extend * F.GetRotation()).GetNormalized());
			const FVector Reach = (A * Parent).TransformVector(F.TransformPosition(Wrist));
			// Mesh faces +Y; the right shoulder is on -X. Sweep out, forward, then across.
			const FVector Aim(-.95 + 1.47*Sweep, .36 + .68*Sweep, .67 - 1.02*Sweep);
			const FQuat Turn = FQuat::Slerp(FQuat::Identity,
				FQuat::FindBetweenNormals(Reach.GetSafeNormal(), Aim.GetSafeNormal()), Weight*.85);
			A.SetRotation((Parent.GetRotation().Inverse()*Turn*Parent.GetRotation()*A.GetRotation()).GetNormalized());
			AP.Add(A.GetTranslation()); AR.Add(A.GetRotation()); AS.Add(A.GetScale3D());
			FP.Add(F.GetTranslation()); FR.Add(F.GetRotation()); FS.Add(F.GetScale3D());
			if (I==7 || I==8) UE_LOG(LogTemp, Display, TEXT("Arc frame %d shoulder to wrist: %s"), I, *Turn.RotateVector(Reach).ToString());
		}
		Ok &= Controller.SetBoneTrackKeys(Arm,AP,AR,AS,false);
		Ok &= Controller.SetBoneTrackKeys(Fore,FP,FR,FS,false);
	}
	else Ok = false;
	Controller.CloseBracket(false);
	if (!Ok || !SaveAssetPackage(Cut)) return false;
	return BuildMontageAsset(Path,TEXT("AM_OpenArc"),Source->GetSkeleton(),Cut,TEXT("UpperBody"),0,0,.12f,.14f)
		&& BuildMontageAsset(Path,TEXT("AM_OpenArcPlanted"),Source->GetSkeleton(),Cut,TEXT("DefaultSlot"),0,0,.12f,.14f);
#else
	return false;
#endif
}

bool UEncounterAnimAssetBuilder::BuildEncounterAnimationAssets()
{
#if WITH_EDITOR
	// 1. Load Mannequin skeleton & register UpperBody slot in DefaultGroup (so Dodge in DefaultSlot interrupts UpperBody attacks)
	USkeleton* MannySkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
	if (!MannySkel)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to load SK_Mannequin"));
		return false;
	}
	MannySkel->SetSlotGroupName(TEXT("UpperBody"), FAnimSlotGroup::DefaultGroupName);
	MannySkel->MarkPackageDirty();
	SaveAssetPackage(MannySkel);

	// 2. Build /Game/Animations/Adventurer/ABP_Adventurer linking unmodified ABP_Quinn + UpperBody layered blend + DefaultSlot
	UClass* QuinnAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C"));
	if (!QuinnAnimClass)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to load ABP_Quinn_C"));
		return false;
	}

	UAnimBlueprint* AdventurerABP = CreateOrResetAnimBlueprint(TEXT("/Game/Animations/Adventurer"), TEXT("ABP_Adventurer"), MannySkel);
	UAnimationGraph* AdvGraph = FindMainAnimGraph(AdventurerABP);
	UAnimGraphNode_Root* AdvRoot = ClearAnimGraphKeepRoot(AdvGraph);
	if (!AdventurerABP || !AdvGraph || !AdvRoot)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to prepare ABP_Adventurer AnimGraph"));
		return false;
	}

	auto SpawnNode = [&](auto* Template) -> decltype(Template)
	{
		AdvGraph->AddNode(Template, true, false);
		Template->CreateNewGuid();
		Template->PostPlacedNewNode();
		Template->AllocateDefaultPins();
		return Template;
	};

	// Linked Anim Graph -> ABP_Quinn (100% unmodified locomotion + Foot IK)
	UAnimGraphNode_LinkedAnimGraph* LinkedQuinn = NewObject<UAnimGraphNode_LinkedAnimGraph>(AdvGraph);
	LinkedQuinn->Node.InstanceClass = QuinnAnimClass;
	LinkedQuinn->NodePosX = -1100;
	LinkedQuinn->NodePosY = 0;
	SpawnNode(LinkedQuinn);

	// Save Cached Pose: Locomotion
	UAnimGraphNode_SaveCachedPose* SaveLoco = NewObject<UAnimGraphNode_SaveCachedPose>(AdvGraph);
	SaveLoco->CacheName = TEXT("Locomotion");
	SaveLoco->NodePosX = -820;
	SaveLoco->NodePosY = 0;
	SpawnNode(SaveLoco);

	// Use Cached Pose (Base for Layered Blend)
	UAnimGraphNode_UseCachedPose* UseLocoBase = NewObject<UAnimGraphNode_UseCachedPose>(AdvGraph);
	UseLocoBase->SaveCachedPoseNode = SaveLoco;
	UseLocoBase->NodePosX = -620;
	UseLocoBase->NodePosY = -120;
	SpawnNode(UseLocoBase);

	// Use Cached Pose (Source for UpperBody Slot)
	UAnimGraphNode_UseCachedPose* UseLocoUpper = NewObject<UAnimGraphNode_UseCachedPose>(AdvGraph);
	UseLocoUpper->SaveCachedPoseNode = SaveLoco;
	UseLocoUpper->NodePosX = -820;
	UseLocoUpper->NodePosY = 180;
	SpawnNode(UseLocoUpper);

	// Slot: UpperBody (for moving Auto-Attack & Adventurer's Strike)
	UAnimGraphNode_Slot* UpperSlot = NewObject<UAnimGraphNode_Slot>(AdvGraph);
	UpperSlot->Node.SlotName = TEXT("UpperBody");
	UpperSlot->NodePosX = -560;
	UpperSlot->NodePosY = 180;
	SpawnNode(UpperSlot);

	// Layered Blend Per Bone: blend UpperBody above spine_01 over Locomotion
	UAnimGraphNode_LayeredBoneBlend* LayeredBlend = NewObject<UAnimGraphNode_LayeredBoneBlend>(AdvGraph);
	LayeredBlend->Node.LayerSetup.SetNum(1);
	FBranchFilter SpineFilter;
	SpineFilter.BoneName = TEXT("spine_01");
	SpineFilter.BlendDepth = 0;
	LayeredBlend->Node.LayerSetup[0].BranchFilters.Add(SpineFilter);
	LayeredBlend->Node.bMeshSpaceRotationBlend = true;
	LayeredBlend->NodePosX = -260;
	LayeredBlend->NodePosY = 0;
	SpawnNode(LayeredBlend);

	// Slot: DefaultSlot (full-body Dodge Roll, runs AFTER ABP_Quinn Foot IK & overrides UpperBody)
	UAnimGraphNode_Slot* FullBodySlot = NewObject<UAnimGraphNode_Slot>(AdvGraph);
	FullBodySlot->Node.SlotName = FAnimSlotGroup::DefaultSlotName;
	FullBodySlot->NodePosX = 40;
	FullBodySlot->NodePosY = 0;
	SpawnNode(FullBodySlot);

	AdvRoot->NodePosX = 320;
	AdvRoot->NodePosY = 0;

	// Wire pose pins cleanly
	FindPosePin(LinkedQuinn, EGPD_Output)->MakeLinkTo(FindPosePin(SaveLoco, EGPD_Input));
	FindPosePin(UseLocoBase, EGPD_Output)->MakeLinkTo(FindPosePin(LayeredBlend, EGPD_Input, TEXT("BasePose")));
	FindPosePin(UseLocoUpper, EGPD_Output)->MakeLinkTo(FindPosePin(UpperSlot, EGPD_Input));
	FindPosePin(UpperSlot, EGPD_Output)->MakeLinkTo(FindPosePin(LayeredBlend, EGPD_Input, TEXT("BlendPoses")));
	FindPosePin(LayeredBlend, EGPD_Output)->MakeLinkTo(FindPosePin(FullBodySlot, EGPD_Input));
	FindPosePin(FullBodySlot, EGPD_Output)->MakeLinkTo(FindPosePin(AdvRoot, EGPD_Input));

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AdventurerABP);
	FKismetEditorUtilities::CompileBlueprint(AdventurerABP);
	SaveAssetPackage(AdventurerABP);

	// 3. Build Player Montages (Auto-Attack, Adventurer's Strike, Trimmed Dodge Roll)
	UAnimSequence* SlashA = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/Retargeted/RTG_Sword_Regular_A.RTG_Sword_Regular_A"));
	UAnimSequence* SlashB = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/Retargeted/RTG_Sword_Regular_B.RTG_Sword_Regular_B"));
	UAnimSequence* RollSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/Retargeted/RTG_Roll.RTG_Roll"));

	UAnimMontage* AutoAttackMontage = BuildMontageAsset(
		TEXT("/Game/Animations/Adventurer"), TEXT("AM_AutoAttack"),
		MannySkel, SlashA, TEXT("UpperBody"), 0.0f, 0.0f, 0.06f, 0.12f);

	UAnimMontage* StrikeMontage = BuildMontageAsset(
		TEXT("/Game/Animations/Adventurer"), TEXT("AM_AdventurersStrike"),
		MannySkel, SlashB, TEXT("UpperBody"), 0.0f, 0.0f, 0.06f, 0.14f);

	// Trim Roll to active dive-roll-plant window (0.136s..0.887s = 0.751s) so 0.35s playback is ~2.14x (crisp, natural, not frantic)
	UAnimMontage* DodgeRollMontage = BuildMontageAsset(
		TEXT("/Game/Animations/Adventurer"), TEXT("AM_DodgeRoll"),
		MannySkel, RollSeq, FAnimSlotGroup::DefaultSlotName, 0.136f, 0.887f, 0.04f, 0.10f);

	// 4. Update DA_AdventurersStrike with Strike montage and contact time
	if (UAbilityDefinition* StrikeDA = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike")))
	{
		StrikeDA->AttackMontage = StrikeMontage;
		StrikeDA->ContactTime = 0.27f;
		StrikeDA->MontagePlayRate = 1.0f;
		StrikeDA->HitImpactScale = 1.35f;
		SaveAssetPackage(StrikeDA);
	}

	// 5. Build Sevarog Boss AnimBP (visuals only, zero Paragon donor gameplay logic) + Cone Attack Montage
	USkeleton* SevSkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog_Skeleton.Sevarog_Skeleton"));
	UAnimSequence* SevIdle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Idle.Idle"));
	UAnimSequence* SevUltSwing = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Ultimate_Swing_120fps.Ultimate_Swing_120fps"));

	if (SevSkel && SevIdle && SevUltSwing)
	{
		UAnimBlueprint* SevABP = CreateOrResetAnimBlueprint(TEXT("/Game/Animations/Boss"), TEXT("ABP_SevarogBoss"), SevSkel);
		UAnimationGraph* SevGraph = FindMainAnimGraph(SevABP);
		UAnimGraphNode_Root* SevRoot = ClearAnimGraphKeepRoot(SevGraph);
		if (SevABP && SevGraph && SevRoot)
		{
			auto SpawnSevNode = [&](auto* Template) -> decltype(Template)
			{
				SevGraph->AddNode(Template, true, false);
				Template->CreateNewGuid();
				Template->PostPlacedNewNode();
				Template->AllocateDefaultPins();
				return Template;
			};

			UAnimGraphNode_SequencePlayer* IdlePlayer = NewObject<UAnimGraphNode_SequencePlayer>(SevGraph);
			IdlePlayer->Node.SetSequence(SevIdle);
			IdlePlayer->Node.SetLoopAnimation(true);
			IdlePlayer->NodePosX = -520;
			IdlePlayer->NodePosY = 0;
			SpawnSevNode(IdlePlayer);

			UAnimGraphNode_Slot* SevSlot = NewObject<UAnimGraphNode_Slot>(SevGraph);
			SevSlot->Node.SlotName = FAnimSlotGroup::DefaultSlotName;
			SevSlot->NodePosX = -220;
			SevSlot->NodePosY = 0;
			SpawnSevNode(SevSlot);

			SevRoot->NodePosX = 80;
			SevRoot->NodePosY = 0;

			FindPosePin(IdlePlayer, EGPD_Output)->MakeLinkTo(FindPosePin(SevSlot, EGPD_Input));
			FindPosePin(SevSlot, EGPD_Output)->MakeLinkTo(FindPosePin(SevRoot, EGPD_Input));

			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(SevABP);
			FKismetEditorUtilities::CompileBlueprint(SevABP);
			SaveAssetPackage(SevABP);
		}

		BuildMontageAsset(
			TEXT("/Game/Animations/Boss"), TEXT("AM_SevarogConeAttack"),
			SevSkel, SevUltSwing, FAnimSlotGroup::DefaultSlotName, 0.0f, 0.0f, 0.15f, 0.25f);
	}

	UE_LOG(LogTemp, Display, TEXT("ENCOUNTER_ANIM_ASSETS_BUILT Auto=%d Strike=%d Dodge=%d"),
		AutoAttackMontage != nullptr, StrikeMontage != nullptr, DodgeRollMontage != nullptr);
	return AutoAttackMontage && StrikeMontage && DodgeRollMontage;
#else
	return false;
#endif
}

bool UEncounterAnimAssetBuilder::BuildCommerceUIAssets()
{
#if WITH_EDITOR
	TArray<UWidgetBlueprint*> Assets;
	auto Finish = [](UWidgetBlueprint* BP)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		return SaveAssetPackage(BP);
	};
	bool bCreated = false;
	UWidgetBlueprint* EntryBP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), TEXT("WBP_MenuEntry"), UMenuEntryWidget::StaticClass(), bCreated);
	if (!EntryBP || !EntryBP->WidgetTree) return false;
	if (!EntryBP->WidgetTree->RootWidget)
	{
		UWidgetTree* Tree = EntryBP->WidgetTree;
		USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("EntrySize")); Size->bIsVariable = true;
		Size->SetWidthOverride(280.f); Size->SetHeightOverride(78.f); Tree->RootWidget = Size;
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ActionButton")); Button->bIsVariable = true; Size->AddChild(Button);
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass()); Button->AddChild(Row);
		USizeBox* IconSizer = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("IconSizer")); IconSizer->bIsVariable = true;
		IconSizer->SetWidthOverride(52.f); IconSizer->SetHeightOverride(52.f);
		UImage* Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("IconImage")); Icon->bIsVariable = true;
		UBorder* IconFrame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("IconFrame")); IconFrame->bIsVariable = true;
		IconFrame->SetPadding(FMargin(2.f)); IconFrame->AddChild(Icon); IconSizer->AddChild(IconFrame);
		Row->AddChildToHorizontalBox(IconSizer)->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Text = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TextContainer")); Text->bIsVariable = true;
		UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text);
		TextSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f)); TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TextSlot->SetVerticalAlignment(VAlign_Center);
		for (const TCHAR* Name : {TEXT("NameText"), TEXT("PriceText")})
		{
			UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name)); Label->bIsVariable = true;
			Label->SetAutoWrapText(true); FSlateFontInfo Font = Label->GetFont(); Font.Size = FString(Name) == TEXT("NameText") ? 13 : 11; Label->SetFont(Font);
			Text->AddChildToVerticalBox(Label);
		}
		if (!Finish(EntryBP)) return false;
	}
	auto Place = [](UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget); Slot->SetPosition(Position); Slot->SetSize(Size); Widget->bIsVariable = true;
	};
	auto Label = [&](UCanvasPanel* Canvas, const TCHAR* Name, const TCHAR* Value, FVector2D Position, FVector2D Size, int32 FontSize = 13)
	{
		UWidgetTree* Tree = Canvas->GetTypedOuter<UWidgetTree>();
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name)); Text->SetText(FText::FromString(Value));
		FSlateFontInfo Font = Text->GetFont(); Font.Size = FontSize; Text->SetFont(Font); Text->SetAutoWrapText(true);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(.92f, .92f, .87f)));
		Place(Canvas, Text, Position, Size); return Text;
	};
	auto Button = [&](UCanvasPanel* Canvas, const TCHAR* Name, const TCHAR* Value, FVector2D Position, FVector2D Size)
	{
		UWidgetTree* Tree = Canvas->GetTypedOuter<UWidgetTree>(); UButton* Result = Tree->ConstructWidget<UButton>(UButton::StaticClass(), FName(Name));
		Result->SetBackgroundColor(FLinearColor(.18f, .20f, .20f));
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()); Text->SetText(FText::FromString(Value));
		FSlateFontInfo Font = Text->GetFont(); Font.Size = 13; Text->SetFont(Font); Result->AddChild(Text);
		Place(Canvas, Result, Position, Size); return Result;
	};
	auto Menu = [&](const TCHAR* Name, UClass* Parent, FVector2D Size) -> UCanvasPanel*
	{
		bool bNew = false; UWidgetBlueprint* BP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), Name, Parent, bNew);
		if (!BP || !BP->WidgetTree) return nullptr; Assets.Add(BP);
		if (BP->WidgetTree->RootWidget) return nullptr;
		UWidgetTree* Tree = BP->WidgetTree;
		UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas")); Tree->RootWidget = Root;
		UScaleBox* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly);
		UCanvasPanelSlot* ScaleSlot = Root->AddChildToCanvas(Scale); ScaleSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ScaleSlot->SetOffsets(FMargin(24.f));
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass()); Box->SetWidthOverride(Size.X); Box->SetHeightOverride(Size.Y); Scale->AddChild(Box);
		UCanvasPanel* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WindowCanvas")); Box->AddChild(Canvas);
		UBorder* Background = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBackground")); Background->SetBrushColor(FLinearColor(.035f, .04f, .045f, .98f)); Place(Canvas, Background, FVector2D::ZeroVector, Size);
		UBorder* TitleBand = Tree->ConstructWidget<UBorder>(UBorder::StaticClass()); TitleBand->SetBrushColor(FLinearColor(.10f, .115f, .11f)); Place(Canvas, TitleBand, FVector2D::ZeroVector, FVector2D(Size.X, 60.f));
		UButton* Close = Button(Canvas, TEXT("CloseButton"), TEXT("X"), FVector2D(Size.X - 48.f, 14.f), FVector2D(32.f, 32.f));
		Close->SetToolTipText(FText::FromString(TEXT("Close")));
		CastChecked<UCanvasPanelSlot>(Close->Slot)->SetZOrder(100);
		return Canvas;
	};
	if (UCanvasPanel* Canvas = Menu(TEXT("WBP_VendorMenu_Grid"), UVendorMenuWidget::StaticClass(), FVector2D(1060.f, 650.f)))
	{
		UWidgetTree* Tree = Canvas->GetTypedOuter<UWidgetTree>();
		Label(Canvas, TEXT("VendorTitleText"), TEXT("Quartermaster"), FVector2D(24.f, 17.f), FVector2D(600.f, 30.f), 20);
		Label(Canvas, TEXT("GoodsHeader"), TEXT("Goods & Abilities"), FVector2D(24.f, 78.f), FVector2D(600.f, 22.f));
		Label(Canvas, TEXT("SellHeader"), TEXT("Sell Items"), FVector2D(688.f, 78.f), FVector2D(300.f, 22.f));
		UWidgetSwitcher* Switcher = Tree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("OffersSwitcher")); Place(Canvas, Switcher, FVector2D(24.f, 106.f), FVector2D(620.f, 434.f));
		for (const TCHAR* Name : {TEXT("MerchantGrid"), TEXT("BuybackGrid")})
		{
			UScrollBox* Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass()); Switcher->AddChild(Scroll);
			UUniformGridPanel* Grid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), FName(Name)); Grid->bIsVariable = true; Scroll->AddChild(Grid);
		}
		UUniformGridPanel* Bag = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("SellInventoryGrid")); Place(Canvas, Bag, FVector2D(688.f, 106.f), FVector2D(330.f, 420.f));
		Label(Canvas, TEXT("StatusText"), TEXT(""), FVector2D(24.f, 552.f), FVector2D(990.f, 30.f), 12);
		Button(Canvas, TEXT("MerchantTabButton"), TEXT("Merchant"), FVector2D(24.f, 592.f), FVector2D(132.f, 36.f));
		Button(Canvas, TEXT("BuybackTabButton"), TEXT("Buyback"), FVector2D(168.f, 592.f), FVector2D(132.f, 36.f));
		UTextBlock* Gold = Label(Canvas, TEXT("GoldText"), TEXT("0g"), FVector2D(818.f, 598.f), FVector2D(200.f, 24.f), 16); Gold->SetJustification(ETextJustify::Right); Gold->SetColorAndOpacity(FSlateColor(FLinearColor(.9f, .75f, .35f)));
		if (!Finish(Assets.Last())) return false;
	}
	if (UCanvasPanel* Canvas = Menu(TEXT("WBP_InventoryMenu_Icons"), UInventoryMenuWidget::StaticClass(), FVector2D(900.f, 650.f)))
	{
		UWidgetTree* Tree = Canvas->GetTypedOuter<UWidgetTree>();
		Label(Canvas, TEXT("TitleText"), TEXT("Inventory & Equipment"), FVector2D(24.f, 17.f), FVector2D(550.f, 30.f), 20);
		Label(Canvas, TEXT("GoldText"), TEXT("0g"), FVector2D(650.f, 22.f), FVector2D(170.f, 24.f), 15)->SetJustification(ETextJustify::Right);
		Label(Canvas, TEXT("StatsText"), TEXT(""), FVector2D(24.f, 76.f), FVector2D(850.f, 36.f), 12);
		UVerticalBox* Equipment = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EquippedSlotsBox")); Place(Canvas, Equipment, FVector2D(24.f, 125.f), FVector2D(300.f, 360.f));
		UUniformGridPanel* Bag = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("InventoryGrid")); Place(Canvas, Bag, FVector2D(376.f, 125.f), FVector2D(456.f, 350.f));
		Label(Canvas, TEXT("SelectedItemNameText"), TEXT(""), FVector2D(24.f, 500.f), FVector2D(850.f, 28.f), 16);
		Button(Canvas, TEXT("EquipButton"), TEXT("Equip"), FVector2D(24.f, 548.f), FVector2D(100.f, 36.f));
		Button(Canvas, TEXT("SellButton"), TEXT("Sell"), FVector2D(136.f, 548.f), FVector2D(100.f, 36.f));
		Button(Canvas, TEXT("DeleteButton"), TEXT("Delete"), FVector2D(248.f, 548.f), FVector2D(100.f, 36.f));
		Label(Canvas, TEXT("StatusText"), TEXT(""), FVector2D(24.f, 600.f), FVector2D(850.f, 28.f), 12);
		if (!Finish(Assets.Last())) return false;
	}
	if (UCanvasPanel* Canvas = Menu(TEXT("WBP_AbilityTree_Icons"), UAbilityTreeWidget::StaticClass(), FVector2D(900.f, 650.f)))
	{
		UWidgetTree* Tree = Canvas->GetTypedOuter<UWidgetTree>();
		Label(Canvas, TEXT("HeaderText"), TEXT("Adventurer Abilities"), FVector2D(24.f, 17.f), FVector2D(800.f, 30.f), 20);
		UHorizontalBox* Bar = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionSlotBarBox")); Place(Canvas, Bar, FVector2D(24.f, 80.f), FVector2D(852.f, 64.f));
		UScrollBox* Abilities = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("AbilityNodesBox")); Place(Canvas, Abilities, FVector2D(24.f, 162.f), FVector2D(852.f, 420.f));
		Label(Canvas, TEXT("StatusText"), TEXT(""), FVector2D(24.f, 602.f), FVector2D(852.f, 28.f), 12);
		if (!Finish(Assets.Last())) return false;
	}
	return EntryBP->GeneratedClass && Assets.Num() == 3 && !Assets.ContainsByPredicate([](UWidgetBlueprint* BP) { return !BP || !BP->GeneratedClass; });
#else
	return false;
#endif
}

bool UEncounterAnimAssetBuilder::BuildEncounterBlueprintAndUIAssets()
{
#if WITH_EDITOR
	auto LoadOrCreateBlueprint = [](const FString& PackagePath, const FString& AssetName, UClass* ParentClass, bool& bOutCreated) -> UBlueprint*
	{
		bOutCreated = false;
		const FString FullPkg = PackagePath / AssetName;
		const FString ObjectPath = FullPkg + TEXT(".") + AssetName;
		if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Existing;
		}
		UPackage* Package = CreatePackage(*FullPkg);
		Package->FullyLoad();
		UBlueprint* NewBP = FKismetEditorUtilities::CreateBlueprint(
			ParentClass,
			Package,
			FName(*AssetName),
			BPTYPE_Normal,
			UBlueprint::StaticClass(),
			UBlueprintGeneratedClass::StaticClass(),
			FName(TEXT("EncounterAssetBuilder")));
		if (NewBP)
		{
			FAssetRegistryModule::AssetCreated(NewBP);
			bOutCreated = true;
		}
		return NewBP;
	};

	// 1. Build /Game/UI/WBP_EncounterHUD
	bool bCreatedWidget = false;
	UWidgetBlueprint* HudWidgetBP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), TEXT("WBP_EncounterHUD"), UEncounterHUDWidget::StaticClass(), bCreatedWidget);
	if (!HudWidgetBP || !HudWidgetBP->WidgetTree)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAssetBuilder: Failed to create WBP_EncounterHUD"));
		return false;
	}

	if (HudWidgetBP->WidgetTree->RootWidget == nullptr)
	{
		UWidgetTree* Tree = HudWidgetBP->WidgetTree;
		UCanvasPanel* RootCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		Tree->RootWidget = RootCanvas;

		auto AddProgressBar = [&](const TCHAR* Name, FAnchors Anchors, FVector2D Alignment, FVector2D Position, FVector2D Size, FLinearColor FillColor, float InitialPercent) -> UProgressBar*
		{
			UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), FName(Name));
			Bar->bIsVariable = true;
			Bar->SetPercent(InitialPercent);
			Bar->SetFillColorAndOpacity(FillColor);
			FProgressBarStyle Style = Bar->GetWidgetStyle();
			Style.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.03f, 0.03f, 0.04f, 0.85f));
			Bar->SetWidgetStyle(Style);
			if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Bar))
			{
				Slot->SetAnchors(Anchors);
				Slot->SetAlignment(Alignment);
				Slot->SetPosition(Position);
				Slot->SetSize(Size);
			}
			return Bar;
		};

		auto AddTextBlock = [&](const TCHAR* Name, const TCHAR* DefaultText, FAnchors Anchors, FVector2D Alignment, FVector2D Position, FVector2D Size, int32 FontSize, ETextJustify::Type Justify, bool bAutoSize) -> UTextBlock*
		{
			UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name));
			Text->bIsVariable = true;
			Text->SetText(FText::FromString(DefaultText));
			Text->SetJustification(Justify);
			Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
			Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
			FSlateFontInfo Font = Text->GetFont();
			Font.Size = FontSize;
			Text->SetFont(Font);
			if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Text))
			{
				Slot->SetAnchors(Anchors);
				Slot->SetAlignment(Alignment);
				Slot->SetPosition(Position);
				Slot->SetAutoSize(bAutoSize);
				if (!bAutoSize)
				{
					Slot->SetSize(Size);
				}
			}
			return Text;
		};

		// Top-center Boss Header & Bars
		const FAnchors TopCenter(0.5f, 0.0f, 0.5f, 0.0f);
		AddTextBlock(TEXT("BossNameText"), TEXT("Sevarog"), TopCenter, FVector2D(0.5f, 0.0f), FVector2D(0.0f, 16.0f), FVector2D(380.0f, 24.0f), 16, ETextJustify::Center, true);
		AddProgressBar(TEXT("BossHealthBar"), TopCenter, FVector2D(0.5f, 0.0f), FVector2D(0.0f, 44.0f), FVector2D(380.0f, 28.0f), FLinearColor(0.65f, 0.08f, 0.12f, 1.0f), 1.0f);
		AddTextBlock(TEXT("BossHealthText"), TEXT("1000 / 1000"), TopCenter, FVector2D(0.5f, 0.0f), FVector2D(0.0f, 48.0f), FVector2D(380.0f, 22.0f), 13, ETextJustify::Center, false);
		AddProgressBar(TEXT("BossWindupBar"), TopCenter, FVector2D(0.5f, 0.0f), FVector2D(0.0f, 78.0f), FVector2D(380.0f, 24.0f), FLinearColor(0.90f, 0.35f, 0.05f, 1.0f), 0.5f);
		AddTextBlock(TEXT("BossWindupText"), TEXT("Cleave  1.2s"), TopCenter, FVector2D(0.5f, 0.0f), FVector2D(0.0f, 80.0f), FVector2D(380.0f, 20.0f), 12, ETextJustify::Center, false);

		// Center-upper Encounter Banner
		AddTextBlock(TEXT("EncounterMessageText"), TEXT("Get ready: 3"), FAnchors(0.5f, 0.3f, 0.5f, 0.3f), FVector2D(0.5f, 0.5f), FVector2D(0.0f, 0.0f), FVector2D(600.0f, 44.0f), 26, ETextJustify::Center, true);

		// Bottom-left Player Vitals
		const FAnchors BottomLeft(0.0f, 1.0f, 0.0f, 1.0f);
		AddProgressBar(TEXT("PlayerHealthBar"), BottomLeft, FVector2D(0.0f, 1.0f), FVector2D(20.0f, -64.0f), FVector2D(340.0f, 28.0f), FLinearColor(0.08f, 0.50f, 0.22f, 1.0f), 1.0f);
		AddTextBlock(TEXT("PlayerHealthText"), TEXT("Health  100 / 100"), BottomLeft, FVector2D(0.0f, 1.0f), FVector2D(28.0f, -68.0f), FVector2D(324.0f, 22.0f), 13, ETextJustify::Left, false);
		AddProgressBar(TEXT("PlayerManaBar"), BottomLeft, FVector2D(0.0f, 1.0f), FVector2D(20.0f, -28.0f), FVector2D(340.0f, 28.0f), FLinearColor(0.05f, 0.35f, 0.75f, 1.0f), 1.0f);
		AddTextBlock(TEXT("PlayerManaText"), TEXT("Mana  100 / 100"), BottomLeft, FVector2D(0.0f, 1.0f), FVector2D(28.0f, -32.0f), FVector2D(324.0f, 22.0f), 13, ETextJustify::Left, false);

		// Bottom-center Combat Status (Dodge & Strike)
		const FAnchors BottomCenter(0.5f, 1.0f, 0.5f, 1.0f);
		AddTextBlock(TEXT("DodgeStatusText"), TEXT("Dodge  2 / 2   Recharge 0%"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -74.0f), FVector2D(380.0f, 22.0f), 13, ETextJustify::Center, true);
		AddProgressBar(TEXT("DodgeRechargeBar"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -52.0f), FVector2D(340.0f, 14.0f), FLinearColor(0.85f, 0.72f, 0.20f, 1.0f), 1.0f);
		AddTextBlock(TEXT("StrikeStatusText"), TEXT("Strike  Ready"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -24.0f), FVector2D(380.0f, 22.0f), 14, ETextJustify::Center, true);

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
	}
	// Non-destructively add InteractionPromptText to WBP_EncounterHUD if missing
	if (UCanvasPanel* ExistingCanvas = Cast<UCanvasPanel>(HudWidgetBP->WidgetTree->RootWidget))
	{
		if (!HudWidgetBP->WidgetTree->FindWidget(TEXT("InteractionPromptText")))
		{
			UTextBlock* PromptText = HudWidgetBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InteractionPromptText"));
			PromptText->bIsVariable = true;
			PromptText->SetText(FText::FromString(TEXT("LOBBY  |  [I] Inventory  [K] Ability Tree")));
			PromptText->SetJustification(ETextJustify::Center);
			PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.92f, 0.65f, 1.0f)));
			PromptText->SetShadowOffset(FVector2D(1.0f, 1.0f));
			PromptText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
			FSlateFontInfo Font = PromptText->GetFont();
			Font.Size = 14;
			PromptText->SetFont(Font);
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(PromptText))
			{
				Slot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(0.0f, -112.0f));
				Slot->SetAutoSize(true);
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
		}
		if (!HudWidgetBP->WidgetTree->FindWidget(TEXT("ActionBarBox")))
		{
			UHorizontalBox* ActionBar = HudWidgetBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionBarBox"));
			ActionBar->bIsVariable = true;
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(ActionBar))
			{
				Slot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(0.0f, -12.0f));
				Slot->SetAutoSize(true);
			}
			// Shift Dodge bar & Interaction prompt slightly upward so they sit cleanly above the WoW Action Bar
			if (UWidget* DodgeBar = HudWidgetBP->WidgetTree->FindWidget(TEXT("DodgeRechargeBar")))
			{
				if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(DodgeBar->Slot)) Slot->SetPosition(FVector2D(0.0f, -76.0f));
			}
			if (UWidget* DodgeText = HudWidgetBP->WidgetTree->FindWidget(TEXT("DodgeStatusText")))
			{
				if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(DodgeText->Slot)) Slot->SetPosition(FVector2D(0.0f, -96.0f));
			}
			if (UWidget* Prompt = HudWidgetBP->WidgetTree->FindWidget(TEXT("InteractionPromptText")))
			{
				if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Prompt->Slot)) Slot->SetPosition(FVector2D(0.0f, -128.0f));
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
		}
		if (!HudWidgetBP->WidgetTree->FindWidget(TEXT("PlayerBuffsBox")))
		{
			UHorizontalBox* BuffsBox = HudWidgetBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PlayerBuffsBox"));
			BuffsBox->bIsVariable = true;
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(BuffsBox))
			{
				Slot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
				Slot->SetAlignment(FVector2D(0.0f, 1.0f));
				Slot->SetPosition(FVector2D(20.0f, -104.0f));
				Slot->SetAutoSize(true);
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
		}
		if (!HudWidgetBP->WidgetTree->FindWidget(TEXT("TargetDebuffsBox")))
		{
			UHorizontalBox* DebuffsBox = HudWidgetBP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TargetDebuffsBox"));
			DebuffsBox->bIsVariable = true;
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(DebuffsBox))
			{
				Slot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
				Slot->SetAlignment(FVector2D(0.0f, 1.0f));
				Slot->SetPosition(FVector2D(170.0f, -108.0f));
				Slot->SetAutoSize(true);
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
		}

		// One-time WoW-style centered combat HUD migration (runs only when TargetFrameBorder is not yet present so future user UMG edits are preserved).
		if (!HudWidgetBP->WidgetTree->FindWidget(TEXT("TargetFrameBorder")))
		{
			UWidgetTree* Tree = HudWidgetBP->WidgetTree;
			const FAnchors BottomCenter(0.5f, 1.0f, 0.5f, 1.0f);
			const FAnchors TopRight(1.0f, 0.0f, 1.0f, 0.0f);

			auto MoveCanvasWidget = [&](const TCHAR* WidgetName, FAnchors Anchors, FVector2D Align, FVector2D Pos, FVector2D Size, bool bAutoSize, int32 ZOrder = 1)
			{
				if (UWidget* W = Tree->FindWidget(FName(WidgetName)))
				{
					if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(W->Slot))
					{
						Slot->SetAnchors(Anchors);
						Slot->SetAlignment(Align);
						Slot->SetPosition(Pos);
						Slot->SetAutoSize(bAutoSize);
						if (!bAutoSize)
						{
							Slot->SetSize(Size);
						}
						Slot->SetZOrder(ZOrder);
					}
				}
			};

			// 1. Add BossCastAlertBorder behind BossWindupBar (pulses bright RED/WHITE on interruptible casts)
			if (!Tree->FindWidget(TEXT("BossCastAlertBorder")))
			{
				UBorder* CastBorder = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BossCastAlertBorder"));
				CastBorder->bIsVariable = true;
				CastBorder->SetBrushColor(FLinearColor(0.95f, 0.08f, 0.12f, 0.98f));
				if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(CastBorder))
				{
					Slot->SetAnchors(BottomCenter);
					Slot->SetAlignment(FVector2D(0.5f, 1.0f));
					Slot->SetPosition(FVector2D(0.0f, -206.0f));
					Slot->SetSize(FVector2D(392.0f, 40.0f));
					Slot->SetZOrder(0);
				}
			}

			// 2. Add mirrored WoW Target Unit Frame (Right of center, opposite Player Health Bar)
			UBorder* TargetBorder = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TargetFrameBorder"));
			TargetBorder->bIsVariable = true;
			TargetBorder->SetBrushColor(FLinearColor(0.98f, 0.80f, 0.18f, 0.95f));
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(TargetBorder))
			{
				Slot->SetAnchors(BottomCenter);
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(300.0f, -142.0f));
				Slot->SetSize(FVector2D(268.0f, 42.0f));
				Slot->SetZOrder(0);
			}

			UTextBlock* TargetName = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TargetNameText"));
			TargetName->bIsVariable = true;
			TargetName->SetText(FText::FromString(TEXT("TARGET: Sevarog")));
			TargetName->SetJustification(ETextJustify::Center);
			TargetName->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.95f, 0.65f, 1.0f)));
			TargetName->SetShadowOffset(FVector2D(1.0f, 1.0f));
			TargetName->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
			{
				FSlateFontInfo Font = TargetName->GetFont();
				Font.Size = 13;
				TargetName->SetFont(Font);
			}
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(TargetName))
			{
				Slot->SetAnchors(BottomCenter);
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(300.0f, -188.0f));
				Slot->SetSize(FVector2D(268.0f, 22.0f));
				Slot->SetZOrder(2);
			}

			UProgressBar* TargetHPBar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("TargetHealthBar"));
			TargetHPBar->bIsVariable = true;
			TargetHPBar->SetPercent(1.0f);
			TargetHPBar->SetFillColorAndOpacity(FLinearColor(0.76f, 0.16f, 0.20f, 1.0f));
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(TargetHPBar))
			{
				Slot->SetAnchors(BottomCenter);
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(300.0f, -146.0f));
				Slot->SetSize(FVector2D(260.0f, 34.0f));
				Slot->SetZOrder(1);
			}

			UTextBlock* TargetHPText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TargetHealthText"));
			TargetHPText->bIsVariable = true;
			TargetHPText->SetText(FText::FromString(TEXT("1000 / 1000  |  100%")));
			TargetHPText->SetJustification(ETextJustify::Center);
			TargetHPText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			TargetHPText->SetShadowOffset(FVector2D(1.0f, 1.0f));
			TargetHPText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
			{
				FSlateFontInfo Font = TargetHPText->GetFont();
				Font.Size = 13;
				TargetHPText->SetFont(Font);
			}
			if (UCanvasPanelSlot* Slot = ExistingCanvas->AddChildToCanvas(TargetHPText))
			{
				Slot->SetAnchors(BottomCenter);
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(300.0f, -153.0f));
				Slot->SetSize(FVector2D(252.0f, 22.0f));
				Slot->SetZOrder(2);
			}

			// 3. Reposition existing widgets into the WoW-style centered combat layout
			// Center-Lower Cast Bar (prominent, right above combat cluster)
			MoveCanvasWidget(TEXT("BossWindupBar"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -210.0f), FVector2D(384.0f, 32.0f), false, 1);
			MoveCanvasWidget(TEXT("BossWindupText"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -215.0f), FVector2D(384.0f, 22.0f), false, 2);
			if (UTextBlock* CastTxt = Cast<UTextBlock>(Tree->FindWidget(TEXT("BossWindupText"))))
			{
				FSlateFontInfo Font = CastTxt->GetFont();
				Font.Size = 14;
				CastTxt->SetFont(Font);
			}

			// Player Unit Frame (Left of center, with Buffs tucked right underneath)
			MoveCanvasWidget(TEXT("PlayerHealthBar"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(-300.0f, -146.0f), FVector2D(260.0f, 34.0f), false, 1);
			MoveCanvasWidget(TEXT("PlayerHealthText"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(-300.0f, -153.0f), FVector2D(252.0f, 22.0f), false, 2);
			if (UTextBlock* PlayerHPTxt = Cast<UTextBlock>(Tree->FindWidget(TEXT("PlayerHealthText"))))
			{
				PlayerHPTxt->SetJustification(ETextJustify::Center);
			}
			MoveCanvasWidget(TEXT("PlayerBuffsBox"), BottomCenter, FVector2D(0.0f, 1.0f), FVector2D(-430.0f, -108.0f), FVector2D::ZeroVector, true, 2);

			// Target Debuffs tucked directly beneath Target Unit Frame
			MoveCanvasWidget(TEXT("TargetDebuffsBox"), BottomCenter, FVector2D(0.0f, 1.0f), FVector2D(170.0f, -108.0f), FVector2D::ZeroVector, true, 2);

			// Center Resource (Mana), Dodge, and Action Bar stack
			MoveCanvasWidget(TEXT("PlayerManaBar"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -124.0f), FVector2D(280.0f, 20.0f), false, 1);
			MoveCanvasWidget(TEXT("PlayerManaText"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -126.0f), FVector2D(280.0f, 18.0f), false, 2);
			if (UTextBlock* ManaTxt = Cast<UTextBlock>(Tree->FindWidget(TEXT("PlayerManaText"))))
			{
				ManaTxt->SetJustification(ETextJustify::Center);
				FSlateFontInfo Font = ManaTxt->GetFont();
				Font.Size = 11;
				ManaTxt->SetFont(Font);
			}
			MoveCanvasWidget(TEXT("DodgeStatusText"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -100.0f), FVector2D::ZeroVector, true, 2);
			MoveCanvasWidget(TEXT("DodgeRechargeBar"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -82.0f), FVector2D(280.0f, 12.0f), false, 1);
			MoveCanvasWidget(TEXT("ActionBarBox"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -14.0f), FVector2D::ZeroVector, true, 2);
			MoveCanvasWidget(TEXT("InteractionPromptText"), BottomCenter, FVector2D(0.5f, 1.0f), FVector2D(0.0f, -258.0f), FVector2D::ZeroVector, true, 2);

			// Top-Right Boss Encounter Frame (stays visible even while target-swapping to Runestones!)
			MoveCanvasWidget(TEXT("BossNameText"), TopRight, FVector2D(1.0f, 0.0f), FVector2D(-24.0f, 18.0f), FVector2D(280.0f, 22.0f), true, 2);
			MoveCanvasWidget(TEXT("BossHealthBar"), TopRight, FVector2D(1.0f, 0.0f), FVector2D(-24.0f, 44.0f), FVector2D(280.0f, 24.0f), false, 1);
			MoveCanvasWidget(TEXT("BossHealthText"), TopRight, FVector2D(1.0f, 0.0f), FVector2D(-24.0f, 46.0f), FVector2D(280.0f, 20.0f), false, 2);

			// Upper-Center Encounter Banner
			MoveCanvasWidget(TEXT("EncounterMessageText"), FAnchors(0.5f, 0.22f, 0.5f, 0.22f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D::ZeroVector, true, 3);

			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(HudWidgetBP);
		}
	}
	FKismetEditorUtilities::CompileBlueprint(HudWidgetBP);
	// Non-destructively upgrade default interruptible cast bar color from old purple to Red if untouched
	if (UEncounterHUDWidget* HudWidgetCDO = HudWidgetBP->GeneratedClass ? Cast<UEncounterHUDWidget>(HudWidgetBP->GeneratedClass->GetDefaultObject()) : nullptr)
	{
		if (HudWidgetCDO->BossInterruptibleCastColor.Equals(FLinearColor(0.58f, 0.22f, 0.92f, 1.0f), 0.02f))
		{
			HudWidgetCDO->BossInterruptibleCastColor = FLinearColor(0.95f, 0.08f, 0.12f, 1.0f);
			FBlueprintEditorUtils::MarkBlueprintAsModified(HudWidgetBP);
			FKismetEditorUtilities::CompileBlueprint(HudWidgetBP);
		}
	}
	SaveAssetPackage(HudWidgetBP);

	auto MakeLabeledButton = [](UWidgetTree* Tree, UCanvasPanel* Canvas, const TCHAR* Name, const TCHAR* Caption, FAnchors Anchors, FVector2D Align, FVector2D Pos, FVector2D Size, FLinearColor BgColor) -> UButton*
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), FName(Name));
		Btn->bIsVariable = true;
		Btn->SetBackgroundColor(BgColor);
		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(Caption));
		FSlateFontInfo Font = Txt->GetFont();
		Font.Size = 12;
		Txt->SetFont(Font);
		Btn->AddChild(Txt);
		if (UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Btn))
		{
			Slot->SetAnchors(Anchors);
			Slot->SetAlignment(Align);
			Slot->SetPosition(Pos);
			Slot->SetSize(Size);
		}
		return Btn;
	};

	auto MakeMenuText = [](UWidgetTree* Tree, UCanvasPanel* Canvas, const TCHAR* Name, const TCHAR* DefaultText, FAnchors Anchors, FVector2D Align, FVector2D Pos, FVector2D Size, int32 FontSize, FLinearColor Color, bool bAutoSize) -> UTextBlock*
	{
		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name));
		Txt->bIsVariable = true;
		Txt->SetText(FText::FromString(DefaultText));
		Txt->SetColorAndOpacity(FSlateColor(Color));
		FSlateFontInfo Font = Txt->GetFont();
		Font.Size = FontSize;
		Txt->SetFont(Font);
		if (UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Txt))
		{
			Slot->SetAnchors(Anchors);
			Slot->SetAlignment(Align);
			Slot->SetPosition(Pos);
			Slot->SetAutoSize(bAutoSize);
			if (!bAutoSize) Slot->SetSize(Size);
		}
		return Txt;
	};

	// 1b. Build /Game/UI/WBP_InventoryMenu
	bool bCreatedInvWBP = false;
	UWidgetBlueprint* InvWidgetBP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), TEXT("WBP_InventoryMenu"), UInventoryMenuWidget::StaticClass(), bCreatedInvWBP);
	if (InvWidgetBP && InvWidgetBP->WidgetTree && InvWidgetBP->WidgetTree->RootWidget == nullptr)
	{
		UWidgetTree* Tree = InvWidgetBP->WidgetTree;
		UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		UBorder* Bg = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBackground"));
		Bg->SetBrushColor(FLinearColor(0.05f, 0.06f, 0.09f, 0.92f));
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Bg))
		{
			Slot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetPosition(FVector2D(0.0f, 0.0f));
			Slot->SetSize(FVector2D(920.0f, 560.0f));
		}

		const FAnchors Center(0.5f, 0.5f, 0.5f, 0.5f);
		MakeMenuText(Tree, Root, TEXT("TitleText"), TEXT("INVENTORY & EQUIPMENT"), Center, FVector2D(0.0f, 0.0f), FVector2D(-440.0f, -264.0f), FVector2D(360.0f, 28.0f), 18, FLinearColor::White, true);
		MakeMenuText(Tree, Root, TEXT("GoldText"), TEXT("Gold: 0g"), Center, FVector2D(1.0f, 0.0f), FVector2D(340.0f, -262.0f), FVector2D(200.0f, 24.0f), 15, FLinearColor(1.0f, 0.85f, 0.30f, 1.0f), true);
		MakeLabeledButton(Tree, Root, TEXT("CloseButton"), TEXT("Close [Esc]"), Center, FVector2D(1.0f, 0.0f), FVector2D(440.0f, -266.0f), FVector2D(96.0f, 30.0f), FLinearColor(0.45f, 0.14f, 0.14f, 1.0f));
		MakeMenuText(Tree, Root, TEXT("StatsText"), TEXT("Max HP: 100 | Weapon: 15-15 | Attack Speed: +0% | Armor: 0"), Center, FVector2D(0.0f, 0.0f), FVector2D(-440.0f, -228.0f), FVector2D(880.0f, 22.0f), 12, FLinearColor(0.75f, 0.90f, 1.0f, 1.0f), false);

		UVerticalBox* EquipBox = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EquippedSlotsBox"));
		EquipBox->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(EquipBox))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-440.0f, -195.0f));
			Slot->SetSize(FVector2D(260.0f, 330.0f));
		}

		UUniformGridPanel* Grid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("InventoryGrid"));
		Grid->bIsVariable = true;
		Grid->SetSlotPadding(FMargin(2.0f));
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Grid))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-165.0f, -195.0f));
			Slot->SetSize(FVector2D(605.0f, 330.0f));
		}

		MakeMenuText(Tree, Root, TEXT("SelectedItemNameText"), TEXT("Select an inventory slot"), Center, FVector2D(0.0f, 0.0f), FVector2D(-440.0f, 150.0f), FVector2D(460.0f, 24.0f), 14, FLinearColor::White, false);
		MakeMenuText(Tree, Root, TEXT("SelectedItemDetailsText"), TEXT("Click an item slot to inspect, equip, sell, or delete."), Center, FVector2D(0.0f, 0.0f), FVector2D(-440.0f, 178.0f), FVector2D(460.0f, 80.0f), 11, FLinearColor(0.85f, 0.85f, 0.88f, 1.0f), false);
		MakeLabeledButton(Tree, Root, TEXT("EquipButton"), TEXT("Equip"), Center, FVector2D(0.0f, 0.0f), FVector2D(60.0f, 160.0f), FVector2D(115.0f, 36.0f), FLinearColor(0.14f, 0.42f, 0.22f, 1.0f));
		MakeLabeledButton(Tree, Root, TEXT("SellButton"), TEXT("Sell"), Center, FVector2D(0.0f, 0.0f), FVector2D(190.0f, 160.0f), FVector2D(115.0f, 36.0f), FLinearColor(0.55f, 0.42f, 0.14f, 1.0f));
		MakeLabeledButton(Tree, Root, TEXT("DeleteButton"), TEXT("Delete"), Center, FVector2D(0.0f, 0.0f), FVector2D(320.0f, 160.0f), FVector2D(115.0f, 36.0f), FLinearColor(0.45f, 0.14f, 0.14f, 1.0f));
		MakeMenuText(Tree, Root, TEXT("StatusText"), TEXT(""), Center, FVector2D(0.0f, 0.0f), FVector2D(60.0f, 212.0f), FVector2D(380.0f, 28.0f), 12, FLinearColor(1.0f, 0.90f, 0.55f, 1.0f), false);

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(InvWidgetBP);
	}
	if (InvWidgetBP)
	{
		FKismetEditorUtilities::CompileBlueprint(InvWidgetBP);
		SaveAssetPackage(InvWidgetBP);
	}

	// 1c. Build /Game/UI/WBP_VendorMenu
	bool bCreatedVendorWBP = false;
	UWidgetBlueprint* VendorWidgetBP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), TEXT("WBP_VendorMenu"), UVendorMenuWidget::StaticClass(), bCreatedVendorWBP);
	if (VendorWidgetBP && VendorWidgetBP->WidgetTree && VendorWidgetBP->WidgetTree->RootWidget == nullptr)
	{
		UWidgetTree* Tree = VendorWidgetBP->WidgetTree;
		UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		const FAnchors Center(0.5f, 0.5f, 0.5f, 0.5f);
		UBorder* Bg = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBackground"));
		Bg->SetBrushColor(FLinearColor(0.05f, 0.06f, 0.09f, 0.93f));
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Bg))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetPosition(FVector2D(0.0f, 0.0f));
			Slot->SetSize(FVector2D(980.0f, 580.0f));
		}

		MakeMenuText(Tree, Root, TEXT("VendorTitleText"), TEXT("Quartermaster"), Center, FVector2D(0.0f, 0.0f), FVector2D(-470.0f, -274.0f), FVector2D(360.0f, 28.0f), 18, FLinearColor::White, true);
		MakeMenuText(Tree, Root, TEXT("GoldText"), TEXT("Your Gold: 0g"), Center, FVector2D(1.0f, 0.0f), FVector2D(360.0f, -272.0f), FVector2D(200.0f, 24.0f), 15, FLinearColor(1.0f, 0.85f, 0.30f, 1.0f), true);
		MakeLabeledButton(Tree, Root, TEXT("CloseButton"), TEXT("Close [Esc]"), Center, FVector2D(1.0f, 0.0f), FVector2D(470.0f, -276.0f), FVector2D(96.0f, 30.0f), FLinearColor(0.45f, 0.14f, 0.14f, 1.0f));

		MakeMenuText(Tree, Root, TEXT("AbilitiesHeader"), TEXT("ABILITY UNLOCKS (TEST: 0g)"), Center, FVector2D(0.0f, 0.0f), FVector2D(-470.0f, -234.0f), FVector2D(320.0f, 22.0f), 13, FLinearColor(0.70f, 0.88f, 1.0f, 1.0f), true);
		UScrollBox* AbilityBox = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("AbilityOffersBox"));
		AbilityBox->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(AbilityBox))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-470.0f, -206.0f));
			Slot->SetSize(FVector2D(350.0f, 440.0f));
		}

		MakeMenuText(Tree, Root, TEXT("GearHeader"), TEXT("GEAR FOR SALE"), Center, FVector2D(0.0f, 0.0f), FVector2D(-105.0f, -234.0f), FVector2D(300.0f, 22.0f), 13, FLinearColor(0.75f, 1.0f, 0.78f, 1.0f), true);
		UScrollBox* GearBox = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("GearOffersBox"));
		GearBox->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(GearBox))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-105.0f, -206.0f));
			Slot->SetSize(FVector2D(315.0f, 440.0f));
		}

		MakeMenuText(Tree, Root, TEXT("SellHeader"), TEXT("SELL FROM INVENTORY"), Center, FVector2D(0.0f, 0.0f), FVector2D(225.0f, -234.0f), FVector2D(240.0f, 22.0f), 13, FLinearColor(1.0f, 0.85f, 0.55f, 1.0f), true);
		UScrollBox* SellBox = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SellInventoryBox"));
		SellBox->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(SellBox))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(225.0f, -206.0f));
			Slot->SetSize(FVector2D(245.0f, 440.0f));
		}

		MakeMenuText(Tree, Root, TEXT("StatusText"), TEXT(""), Center, FVector2D(0.0f, 0.0f), FVector2D(-470.0f, 248.0f), FVector2D(940.0f, 28.0f), 13, FLinearColor(1.0f, 0.92f, 0.55f, 1.0f), false);

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(VendorWidgetBP);
	}
	if (VendorWidgetBP)
	{
		FKismetEditorUtilities::CompileBlueprint(VendorWidgetBP);
		SaveAssetPackage(VendorWidgetBP);
	}

	// 1d. Build /Game/UI/WBP_AbilityTree
	bool bCreatedTreeWBP = false;
	UWidgetBlueprint* TreeWidgetBP = LoadOrCreateWidgetBlueprint(TEXT("/Game/UI"), TEXT("WBP_AbilityTree"), UAbilityTreeWidget::StaticClass(), bCreatedTreeWBP);
	if (TreeWidgetBP && TreeWidgetBP->WidgetTree && TreeWidgetBP->WidgetTree->RootWidget == nullptr)
	{
		UWidgetTree* Tree = TreeWidgetBP->WidgetTree;
		UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		const FAnchors Center(0.5f, 0.5f, 0.5f, 0.5f);
		UBorder* Bg = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBackground"));
		Bg->SetBrushColor(FLinearColor(0.05f, 0.06f, 0.09f, 0.93f));
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Bg))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetPosition(FVector2D(0.0f, 0.0f));
			Slot->SetSize(FVector2D(940.0f, 580.0f));
		}

		MakeMenuText(Tree, Root, TEXT("HeaderText"), TEXT("Adventurer Ability Tree"), Center, FVector2D(0.0f, 0.0f), FVector2D(-450.0f, -274.0f), FVector2D(600.0f, 28.0f), 18, FLinearColor::White, true);
		MakeLabeledButton(Tree, Root, TEXT("CloseButton"), TEXT("Close [Esc]"), Center, FVector2D(1.0f, 0.0f), FVector2D(450.0f, -276.0f), FVector2D(96.0f, 30.0f), FLinearColor(0.45f, 0.14f, 0.14f, 1.0f));

		MakeMenuText(Tree, Root, TEXT("StatusText"), TEXT("Select an Action Bar slot below, then click any UNLOCKED ability to assign it."), Center, FVector2D(0.0f, 0.0f), FVector2D(-450.0f, -236.0f), FVector2D(900.0f, 24.0f), 12, FLinearColor(1.0f, 0.92f, 0.55f, 1.0f), false);

		UHorizontalBox* SlotBar = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionSlotBarBox"));
		SlotBar->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(SlotBar))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-450.0f, -206.0f));
			Slot->SetSize(FVector2D(900.0f, 40.0f));
		}

		UScrollBox* NodesBox = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("AbilityNodesBox"));
		NodesBox->bIsVariable = true;
		if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(NodesBox))
		{
			Slot->SetAnchors(Center);
			Slot->SetAlignment(FVector2D(0.0f, 0.0f));
			Slot->SetPosition(FVector2D(-450.0f, -156.0f));
			Slot->SetSize(FVector2D(900.0f, 428.0f));
		}

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(TreeWidgetBP);
	}
	if (TreeWidgetBP)
	{
		FKismetEditorUtilities::CompileBlueprint(TreeWidgetBP);
		SaveAssetPackage(TreeWidgetBP);
	}

	// 2. Build /Game/Blueprints/Encounter/BP_Adventurer
	bool bCreatedAdv = false;
	UBlueprint* AdvBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_Adventurer"), AAdventurerCharacter::StaticClass(), bCreatedAdv);
	if (!AdvBP)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAssetBuilder: Failed to create BP_Adventurer"));
		return false;
	}
	if (!AdvBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(AdvBP);
	if (AAdventurerCharacter* AdvCDO = AdvBP->GeneratedClass ? Cast<AAdventurerCharacter>(AdvBP->GeneratedClass->GetDefaultObject()) : nullptr)
	{
		if (!AdvCDO->AdventurerStrikeDefinition)
		{
			AdvCDO->AdventurerStrikeDefinition = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!AdvCDO->AdventurerFlourishDefinition)
		{
			AdvCDO->AdventurerFlourishDefinition = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!AdvCDO->StartingWeapon)
		{
			AdvCDO->StartingWeapon = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_TrainingSword.DA_TrainingSword"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (UAutoAttackComponent* AutoAttack = AdvCDO->FindComponentByClass<UAutoAttackComponent>())
		{
			if (!AutoAttack->AttackMontage)
			{
				AutoAttack->AttackMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_AutoAttack.AM_AutoAttack"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (!AutoAttack->SwingSound)
			{
				AutoAttack->SwingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AutoAttack_Swing.SFX_AutoAttack_Swing"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (!AutoAttack->HitSound)
			{
				AutoAttack->HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AutoAttack_Hit.SFX_AutoAttack_Hit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
		}
		if (UAbilityComponent* AbilityComp = AdvCDO->FindComponentByClass<UAbilityComponent>())
		{
			if (!AbilityComp->DefaultHitImpactSound)
			{
				AbilityComp->DefaultHitImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Hit.SFX_AdventurersStrike_Hit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (AbilityComp->AllClassAbilities.Num() == 0)
			{
				const TCHAR* AbilityPaths[] = {
					TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"),
					TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"),
					TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"),
					TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"),
					TEXT("/Game/Testing/DA_Dash.DA_Dash"),
					TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"),
					TEXT("/Game/Testing/DA_AdventurersPoise.DA_AdventurersPoise"),
					TEXT("/Game/Testing/DA_AdventurersRage.DA_AdventurersRage")
				};
				for (const TCHAR* Path : AbilityPaths)
				{
					if (UAbilityDefinition* Ability = LoadObject<UAbilityDefinition>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
					{
						AbilityComp->AllClassAbilities.AddUnique(Ability);
					}
				}
			}
		}
		if (UDodgeComponent* Dodge = AdvCDO->FindComponentByClass<UDodgeComponent>())
		{
			if (!Dodge->RollMontage)
			{
				Dodge->RollMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_DodgeRoll.AM_DodgeRoll"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
		}
		if (AdvCDO->GetMesh() && (!AdvCDO->GetMesh()->GetAnimClass() || AdvCDO->GetMesh()->GetAnimClass()->GetName().StartsWith(TEXT("ABP_Quinn"))))
		{
			if (UClass* AdvAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Animations/Adventurer/ABP_Adventurer.ABP_Adventurer_C"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				AdvCDO->GetMesh()->SetAnimInstanceClass(AdvAnimClass);
			}
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(AdvBP);
	}
	FKismetEditorUtilities::CompileBlueprint(AdvBP);
	SaveAssetPackage(AdvBP);

	// 3. Build /Game/Blueprints/Encounter/BP_ShacklesRunestone & BP_ShadowLaserEye
	bool bCreatedRunestone = false;
	UBlueprint* RunestoneBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_ShacklesRunestone"), AShacklesRunestoneActor::StaticClass(), bCreatedRunestone);
	if (RunestoneBP)
	{
		FKismetEditorUtilities::CompileBlueprint(RunestoneBP);
		SaveAssetPackage(RunestoneBP);
	}

	bool bCreatedLaserEye = false;
	UBlueprint* LaserEyeBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_ShadowLaserEye"), AShadowLaserEyeActor::StaticClass(), bCreatedLaserEye);
	if (LaserEyeBP)
	{
		if (!LaserEyeBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(LaserEyeBP);
		if (AShadowLaserEyeActor* EyeCDO = LaserEyeBP->GeneratedClass ? Cast<AShadowLaserEyeActor>(LaserEyeBP->GeneratedClass->GetDefaultObject()) : nullptr)
		{
			if (!EyeCDO->LockSound)
			{
				EyeCDO->LockSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_LaserLock.SFX_Boss_LaserLock"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (!EyeCDO->FireSound)
			{
				EyeCDO->FireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_LaserFire.SFX_Boss_LaserFire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			FBlueprintEditorUtils::MarkBlueprintAsModified(LaserEyeBP);
		}
		FKismetEditorUtilities::CompileBlueprint(LaserEyeBP);
		SaveAssetPackage(LaserEyeBP);
	}

	// 3a. Build /Game/Blueprints/Encounter/BP_SevarogBoss
	bool bCreatedBoss = false;
	UBlueprint* BossBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_SevarogBoss"), ATestEncounterBoss::StaticClass(), bCreatedBoss);
	if (!BossBP)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAssetBuilder: Failed to create BP_SevarogBoss"));
		return false;
	}
	if (!BossBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(BossBP);
	if (ATestEncounterBoss* BossCDO = BossBP->GeneratedClass ? Cast<ATestEncounterBoss>(BossBP->GeneratedClass->GetDefaultObject()) : nullptr)
	{
		if (!BossCDO->BossAnimClass)
		{
			BossCDO->BossAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Animations/Boss/ABP_SevarogBoss.ABP_SevarogBoss_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->ConeAttackMontage)
		{
			BossCDO->ConeAttackMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Boss/AM_SevarogConeAttack.AM_SevarogConeAttack"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->IdleAnimation)
		{
			BossCDO->IdleAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Idle.Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->MoveAnimation)
		{
			BossCDO->MoveAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Jog_Fwd.Jog_Fwd"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->ChannelAnimation)
		{
			BossCDO->ChannelAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Subjugation.Subjugation"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->HoverAnimation)
		{
			BossCDO->HoverAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Jump_Fall_Loop.Jump_Fall_Loop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->DeathAnimation)
		{
			BossCDO->DeathAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Death_front.Death_front"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->ConeWindupSound)
		{
			BossCDO->ConeWindupSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeWindup.SFX_Boss_ConeWindup"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->ConeImpactSound)
		{
			BossCDO->ConeImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeImpact.SFX_Boss_ConeImpact"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->PlayerHitSound)
		{
			BossCDO->PlayerHitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_PlayerHit.SFX_Boss_PlayerHit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->SoulBoltCastSound)
		{
			BossCDO->SoulBoltCastSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_SoulBoltCast.SFX_Boss_SoulBoltCast"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->SoulBoltImpactSound)
		{
			BossCDO->SoulBoltImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeImpact.SFX_Boss_ConeImpact"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->CastInterruptedSound)
		{
			BossCDO->CastInterruptedSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Ability_Interrupt.SFX_Ability_Interrupt"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->TeleportSound)
		{
			BossCDO->TeleportSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_Teleport.SFX_Boss_Teleport"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->CataclysmChannelSound)
		{
			BossCDO->CataclysmChannelSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_CataclysmChannel.SFX_Boss_CataclysmChannel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->CataclysmBlastSound)
		{
			BossCDO->CataclysmBlastSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_CataclysmBlast.SFX_Boss_CataclysmBlast"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!BossCDO->ShacklesPulseSound)
		{
			BossCDO->ShacklesPulseSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ShacklesPulse.SFX_Boss_ShacklesPulse"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (RunestoneBP && RunestoneBP->GeneratedClass && (!BossCDO->RunestoneClass || BossCDO->RunestoneClass == AShacklesRunestoneActor::StaticClass()))
		{
			BossCDO->RunestoneClass = RunestoneBP->GeneratedClass;
		}
		if (LaserEyeBP && LaserEyeBP->GeneratedClass && (!BossCDO->ShadowLaserEyeClass || BossCDO->ShadowLaserEyeClass == AShadowLaserEyeActor::StaticClass()))
		{
			BossCDO->ShadowLaserEyeClass = LaserEyeBP->GeneratedClass;
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(BossBP);
	}
	FKismetEditorUtilities::CompileBlueprint(BossBP);
	SaveAssetPackage(BossBP);

	// 3b. Wire default audio non-destructively onto DA_AdventurersStrike
	if (UAbilityDefinition* StrikeDA = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		bool bModifiedStrike = false;
		if (!StrikeDA->CastSwingSound)
		{
			StrikeDA->CastSwingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Swing.SFX_AdventurersStrike_Swing"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			bModifiedStrike = bModifiedStrike || StrikeDA->CastSwingSound != nullptr;
		}
		if (!StrikeDA->HitImpactSound)
		{
			StrikeDA->HitImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Hit.SFX_AdventurersStrike_Hit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			bModifiedStrike = bModifiedStrike || StrikeDA->HitImpactSound != nullptr;
		}
		if (bModifiedStrike)
		{
			SaveAssetPackage(StrikeDA);
		}
	}

	// 4. Build /Game/Blueprints/Encounter/BP_EncounterHUD
	bool bCreatedHud = false;
	UBlueprint* HudBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_EncounterHUD"), AEncounterHUD::StaticClass(), bCreatedHud);
	if (!HudBP)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAssetBuilder: Failed to create BP_EncounterHUD"));
		return false;
	}
	if (!HudBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(HudBP);
	if (AEncounterHUD* HudCDO = HudBP->GeneratedClass ? Cast<AEncounterHUD>(HudBP->GeneratedClass->GetDefaultObject()) : nullptr)
	{
		if (!HudCDO->HUDWidgetClass && HudWidgetBP->GeneratedClass)
		{
			HudCDO->HUDWidgetClass = HudWidgetBP->GeneratedClass;
		}
		if (!HudCDO->InventoryWidgetClass && InvWidgetBP && InvWidgetBP->GeneratedClass)
		{
			HudCDO->InventoryWidgetClass = InvWidgetBP->GeneratedClass;
		}
		if (!HudCDO->VendorWidgetClass && VendorWidgetBP && VendorWidgetBP->GeneratedClass)
		{
			HudCDO->VendorWidgetClass = VendorWidgetBP->GeneratedClass;
		}
		if (!HudCDO->AbilityTreeWidgetClass && TreeWidgetBP && TreeWidgetBP->GeneratedClass)
		{
			HudCDO->AbilityTreeWidgetClass = TreeWidgetBP->GeneratedClass;
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(HudBP);
	}
	FKismetEditorUtilities::CompileBlueprint(HudBP);
	SaveAssetPackage(HudBP);

	// 4b. Build /Game/Blueprints/Encounter/BP_EncounterVendor
	bool bCreatedVendor = false;
	UBlueprint* VendorBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_EncounterVendor"), AEncounterVendorActor::StaticClass(), bCreatedVendor);
	if (VendorBP)
	{
		if (!VendorBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(VendorBP);
		if (AEncounterVendorActor* VendorCDO = VendorBP->GeneratedClass ? Cast<AEncounterVendorActor>(VendorBP->GeneratedClass->GetDefaultObject()) : nullptr)
		{
			if (VendorCDO->AbilityOffers.Num() == 0)
			{
				const TCHAR* UnlockableAbilityPaths[] = {
					TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"),
					TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"),
					TEXT("/Game/Testing/DA_Dash.DA_Dash"),
					TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"),
					TEXT("/Game/Testing/DA_AdventurersPoise.DA_AdventurersPoise"),
					TEXT("/Game/Testing/DA_AdventurersRage.DA_AdventurersRage")
				};
				for (const TCHAR* Path : UnlockableAbilityPaths)
				{
					if (UAbilityDefinition* Ability = LoadObject<UAbilityDefinition>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
					{
						FVendorAbilityOffer Offer;
						Offer.Ability = Ability;
						Offer.GoldCost = Ability->VendorTestGoldCost;
						VendorCDO->AbilityOffers.Add(Offer);
					}
				}
			}
			if (VendorCDO->GearOffers.Num() == 0)
			{
				struct FGearStockSpec { const TCHAR* Path; int32 Cost; };
				const FGearStockSpec Stock[] = {
					{ TEXT("/Game/Testing/DA_IronSword.DA_IronSword"), 50 },
					{ TEXT("/Game/Testing/DA_VanguardChest.DA_VanguardChest"), 40 },
					{ TEXT("/Game/Testing/DA_SwiftBoots.DA_SwiftBoots"), 40 },
					{ TEXT("/Game/Testing/DA_ChampionBlade.DA_ChampionBlade"), 100 }
				};
				for (const FGearStockSpec& Spec : Stock)
				{
					if (UGearItemDefinition* Item = LoadObject<UGearItemDefinition>(nullptr, Spec.Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
					{
						FVendorGearOffer Offer;
						Offer.Item = Item;
						Offer.GoldCost = Spec.Cost;
						VendorCDO->GearOffers.Add(Offer);
					}
				}
			}
			FBlueprintEditorUtils::MarkBlueprintAsModified(VendorBP);
		}
		FKismetEditorUtilities::CompileBlueprint(VendorBP);
		SaveAssetPackage(VendorBP);
	}

	// 4c. Build /Game/Blueprints/Encounter/BP_ArenaGate
	bool bCreatedGate = false;
	UBlueprint* GateBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_ArenaGate"), AEncounterArenaGate::StaticClass(), bCreatedGate);
	if (GateBP)
	{
		FKismetEditorUtilities::CompileBlueprint(GateBP);
		SaveAssetPackage(GateBP);
	}

	// 5. Build /Game/Blueprints/Encounter/BP_EncounterGameMode
	bool bCreatedGM = false;
	UBlueprint* GameModeBP = LoadOrCreateBlueprint(TEXT("/Game/Blueprints/Encounter"), TEXT("BP_EncounterGameMode"), AMyBossRushGameMode::StaticClass(), bCreatedGM);
	if (!GameModeBP)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAssetBuilder: Failed to create BP_EncounterGameMode"));
		return false;
	}
	if (!GameModeBP->GeneratedClass) FKismetEditorUtilities::CompileBlueprint(GameModeBP);
	if (AMyBossRushGameMode* ModeCDO = GameModeBP->GeneratedClass ? Cast<AMyBossRushGameMode>(GameModeBP->GeneratedClass->GetDefaultObject()) : nullptr)
	{
		if (bCreatedGM || ModeCDO->DefaultPawnClass == AAdventurerCharacter::StaticClass() || !ModeCDO->DefaultPawnClass)
		{
			ModeCDO->DefaultPawnClass = AdvBP->GeneratedClass;
		}
		if (bCreatedGM || ModeCDO->HUDClass == AEncounterHUD::StaticClass() || !ModeCDO->HUDClass)
		{
			ModeCDO->HUDClass = HudBP->GeneratedClass;
		}
		if (bCreatedGM || ModeCDO->BossClass == ATestEncounterBoss::StaticClass() || !ModeCDO->BossClass)
		{
			ModeCDO->BossClass = BossBP->GeneratedClass;
		}
		if (ModeCDO->VictoryGearRewards.Num() == 0)
		{
			const TCHAR* RewardPaths[] = {
				TEXT("/Game/Testing/DA_IronSword.DA_IronSword"),
				TEXT("/Game/Testing/DA_VanguardChest.DA_VanguardChest"),
				TEXT("/Game/Testing/DA_SwiftBoots.DA_SwiftBoots"),
				TEXT("/Game/Testing/DA_ChampionBlade.DA_ChampionBlade")
			};
			for (const TCHAR* Path : RewardPaths)
			{
				if (UGearItemDefinition* Reward = LoadObject<UGearItemDefinition>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					ModeCDO->VictoryGearRewards.Add(Reward);
				}
			}
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(GameModeBP);
	}
	FKismetEditorUtilities::CompileBlueprint(GameModeBP);
	SaveAssetPackage(GameModeBP);

	UE_LOG(LogTemp, Display, TEXT("ENCOUNTER_BP_UI_ASSETS_BUILT WBP=%d InvWBP=%d VendorWBP=%d TreeWBP=%d Adv=%d Boss=%d HUD=%d Vendor=%d Gate=%d GM=%d"),
		HudWidgetBP->GeneratedClass != nullptr,
		InvWidgetBP && InvWidgetBP->GeneratedClass != nullptr,
		VendorWidgetBP && VendorWidgetBP->GeneratedClass != nullptr,
		TreeWidgetBP && TreeWidgetBP->GeneratedClass != nullptr,
		AdvBP->GeneratedClass != nullptr,
		BossBP->GeneratedClass != nullptr,
		HudBP->GeneratedClass != nullptr,
		VendorBP && VendorBP->GeneratedClass != nullptr,
		GateBP && GateBP->GeneratedClass != nullptr,
		GameModeBP->GeneratedClass != nullptr);

	return HudWidgetBP->GeneratedClass && InvWidgetBP && InvWidgetBP->GeneratedClass && VendorWidgetBP && VendorWidgetBP->GeneratedClass && TreeWidgetBP && TreeWidgetBP->GeneratedClass && AdvBP->GeneratedClass && BossBP->GeneratedClass && HudBP->GeneratedClass && VendorBP && VendorBP->GeneratedClass && GateBP && GateBP->GeneratedClass && GameModeBP->GeneratedClass;
#else
	return false;
#endif
}

bool UEncounterAnimAssetBuilder::BuildAdventurerLocomotionAssets()
{
#if WITH_EDITOR
	// 1. Load Mannequin skeleton, Quinn preview mesh, Quinn base locomotion sequences, and unmodified ABP_Quinn (for airborne Jump/Fall/Land).
	USkeleton* MannySkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
	USkeletalMesh* QuinnMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn"));
	UAnimSequence* IdleSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/Quinn/MF_Idle.MF_Idle"));
	UAnimSequence* WalkFwdSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/Quinn/MF_Walk_Fwd.MF_Walk_Fwd"));
	UAnimSequence* RunFwdSeq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/Quinn/MF_Run_Fwd.MF_Run_Fwd"));
	UClass* QuinnAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C"));

	if (!MannySkel || !IdleSeq || !WalkFwdSeq || !RunFwdSeq || !QuinnAnimClass)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Missing Quinn locomotion prerequisites (Skel=%d Idle=%d Walk=%d Run=%d ABP=%d)"),
			MannySkel != nullptr, IdleSeq != nullptr, WalkFwdSeq != nullptr, RunFwdSeq != nullptr, QuinnAnimClass != nullptr);
		return false;
	}

	// Ensure UpperBody slot exists in DefaultGroup without touching any attack montages.
	MannySkel->SetSlotGroupName(TEXT("UpperBody"), FAnimSlotGroup::DefaultGroupName);
	MannySkel->MarkPackageDirty();
	SaveAssetPackage(MannySkel);

	// 2. Create reversed backpedal sequences (MF_Walk_Bwd, MF_Run_Bwd) if not already present (preserves user replacements later).
	auto LoadOrCreateReversedAnim = [&](const TCHAR* AssetName, UAnimSequence* SourceSeq) -> UAnimSequence*
	{
		const FString FullPkg = FString::Printf(TEXT("/Game/Animations/Adventurer/%s"), AssetName);
		const FString ObjPath = FullPkg + TEXT(".") + AssetName;
		if (UAnimSequence* Existing = LoadObject<UAnimSequence>(nullptr, *ObjPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Existing;
		}
		UPackage* Package = CreatePackage(*FullPkg);
		Package->FullyLoad();
		UAnimSequence* Reversed = DuplicateObject<UAnimSequence>(SourceSeq, Package, FName(AssetName));
		if (!Reversed) return nullptr;
		Reversed->SetFlags(RF_Public | RF_Standalone);
		Reversed->RateScale = -1.0f;
		Reversed->PostEditChange();
		FAssetRegistryModule::AssetCreated(Reversed);
		SaveAssetPackage(Reversed);
		return Reversed;
	};

	UAnimSequence* WalkBwdSeq = LoadOrCreateReversedAnim(TEXT("MF_Walk_Bwd"), WalkFwdSeq);
	UAnimSequence* RunBwdSeq = LoadOrCreateReversedAnim(TEXT("MF_Run_Bwd"), RunFwdSeq);
	if (!WalkBwdSeq || !RunBwdSeq)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to create backpedal sequences"));
		return false;
	}

	// 3. Create or load 2D directional locomotion BlendSpace (/Game/Animations/Adventurer/BS_Adventurer_Locomotion).
	const FString BsPkgPath = TEXT("/Game/Animations/Adventurer/BS_Adventurer_Locomotion");
	const FString BsObjPath = BsPkgPath + TEXT(".BS_Adventurer_Locomotion");
	UBlendSpace* LocomotionBS = LoadObject<UBlendSpace>(nullptr, *BsObjPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	bool bCreatedBS = false;
	if (!LocomotionBS)
	{
		UPackage* BsPackage = CreatePackage(*BsPkgPath);
		BsPackage->FullyLoad();
		UBlendSpaceFactoryNew* BsFactory = NewObject<UBlendSpaceFactoryNew>();
		BsFactory->TargetSkeleton = MannySkel;
		BsFactory->PreviewSkeletalMesh = QuinnMesh;
		LocomotionBS = Cast<UBlendSpace>(BsFactory->FactoryCreateNew(
			UBlendSpace::StaticClass(), BsPackage, TEXT("BS_Adventurer_Locomotion"),
			RF_Public | RF_Standalone, nullptr, GWarn));
		if (LocomotionBS)
		{
			FAssetRegistryModule::AssetCreated(LocomotionBS);
			bCreatedBS = true;
		}
	}
	if (!LocomotionBS)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to create BS_Adventurer_Locomotion"));
		return false;
	}

	// Populate axes and default 2D samples only when newly created or empty so future user edits in the BlendSpace editor are preserved.
	if (bCreatedBS || LocomotionBS->GetNumberOfBlendSamples() == 0)
	{
		if (QuinnMesh)
		{
			LocomotionBS->SetPreviewMesh(QuinnMesh, false);
		}
		LocomotionBS->bLoop = true;
		LocomotionBS->TargetWeightInterpolationSpeedPerSec = 10.0f;
		LocomotionBS->bTargetWeightInterpolationEaseInOut = true;

		if (FStructProperty* BlendParamsProp = FindFProperty<FStructProperty>(UBlendSpace::StaticClass(), TEXT("BlendParameters")))
		{
			if (FBlendParameter* DirParam = BlendParamsProp->ContainerPtrToValuePtr<FBlendParameter>(LocomotionBS, 0))
			{
				DirParam->DisplayName = TEXT("Direction");
				DirParam->Min = -180.0f;
				DirParam->Max = 180.0f;
				DirParam->GridNum = 8;
				DirParam->bSnapToGrid = false;
				DirParam->bWrapInput = true;
			}
			if (FBlendParameter* SpeedParam = BlendParamsProp->ContainerPtrToValuePtr<FBlendParameter>(LocomotionBS, 1))
			{
				SpeedParam->DisplayName = TEXT("Speed");
				SpeedParam->Min = 0.0f;
				SpeedParam->Max = 600.0f;
				SpeedParam->GridNum = 4;
				SpeedParam->bSnapToGrid = false;
				SpeedParam->bWrapInput = false;
			}
		}

		while (LocomotionBS->GetNumberOfBlendSamples() > 0)
		{
			LocomotionBS->DeleteSample(LocomotionBS->GetNumberOfBlendSamples() - 1);
		}

		// Speed = 0 (Idle across all directions)
		const float IdleDirs[] = { -180.0f, -90.0f, 0.0f, 90.0f, 180.0f };
		for (float Dir : IdleDirs)
		{
			LocomotionBS->AddSample(IdleSeq, FVector(Dir, 0.0f, 0.0f));
		}

		// Speed = 230 (Walk Fwd/Strafe + Walk Backpedal)
		LocomotionBS->AddSample(WalkBwdSeq, FVector(-180.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkBwdSeq, FVector(-135.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkFwdSeq, FVector(-90.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkFwdSeq, FVector(0.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkFwdSeq, FVector(90.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkBwdSeq, FVector(135.0f, 230.0f, 0.0f));
		LocomotionBS->AddSample(WalkBwdSeq, FVector(180.0f, 230.0f, 0.0f));

		// Speed = 600 (Run Fwd/Strafe + Run Backpedal)
		LocomotionBS->AddSample(RunBwdSeq, FVector(-180.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunBwdSeq, FVector(-135.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunFwdSeq, FVector(-90.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunFwdSeq, FVector(0.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunFwdSeq, FVector(90.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunBwdSeq, FVector(135.0f, 600.0f, 0.0f));
		LocomotionBS->AddSample(RunBwdSeq, FVector(180.0f, 600.0f, 0.0f));

		LocomotionBS->ValidateSampleData();
		LocomotionBS->ResampleData();
		LocomotionBS->PostEditChange();
		SaveAssetPackage(LocomotionBS);
	}

	// 4. Reparent /Game/Animations/Adventurer/ABP_Adventurer to UAdventurerAnimInstance and wire 2D BlendSpace + OrientationWarping.
	//    Note: Preserves UpperBody LayeredBoneBlend and DefaultSlot Dodge Roll untouched, and never touches sword swing montages.
	UAnimBlueprint* AdventurerABP = CreateOrResetAnimBlueprint(TEXT("/Game/Animations/Adventurer"), TEXT("ABP_Adventurer"), MannySkel);
	if (!AdventurerABP)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to load/create ABP_Adventurer"));
		return false;
	}

	if (AdventurerABP->ParentClass != UAdventurerAnimInstance::StaticClass())
	{
		AdventurerABP->ParentClass = UAdventurerAnimInstance::StaticClass();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AdventurerABP);
		FKismetEditorUtilities::CompileBlueprint(AdventurerABP);
	}

	UAnimationGraph* AdvGraph = FindMainAnimGraph(AdventurerABP);
	UAnimGraphNode_Root* AdvRoot = ClearAnimGraphKeepRoot(AdvGraph);
	if (!AdvGraph || !AdvRoot)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to prepare ABP_Adventurer AnimGraph"));
		return false;
	}

	auto SpawnNode = [&](auto* Template) -> decltype(Template)
	{
		AdvGraph->AddNode(Template, true, false);
		Template->CreateNewGuid();
		Template->PostPlacedNewNode();
		Template->AllocateDefaultPins();
		return Template;
	};

	auto SpawnVarGet = [&](FName VarName, int32 PosX, int32 PosY) -> UEdGraphPin*
	{
		UK2Node_VariableGet* VarNode = NewObject<UK2Node_VariableGet>(AdvGraph);
		VarNode->VariableReference.SetSelfMember(VarName);
		VarNode->NodePosX = PosX;
		VarNode->NodePosY = PosY;
		SpawnNode(VarNode);
		return VarNode->GetValuePin();
	};

	// Ground Branch: 2D BlendSpace -> LocalToComponent -> OrientationWarping -> ComponentToLocal
	UAnimGraphNode_BlendSpacePlayer* BlendSpaceNode = NewObject<UAnimGraphNode_BlendSpacePlayer>(AdvGraph);
	BlendSpaceNode->SetAnimationAsset(LocomotionBS);
	BlendSpaceNode->Node.SetLoop(true);
	BlendSpaceNode->NodePosX = -2200;
	BlendSpaceNode->NodePosY = 140;
	SpawnNode(BlendSpaceNode);

	UAnimGraphNode_LocalToComponentSpace* LocalToComp = NewObject<UAnimGraphNode_LocalToComponentSpace>(AdvGraph);
	LocalToComp->NodePosX = -1880;
	LocalToComp->NodePosY = 140;
	SpawnNode(LocalToComp);

	UAnimGraphNode_OrientationWarping* OrientWarp = NewObject<UAnimGraphNode_OrientationWarping>(AdvGraph);
	OrientWarp->Node.Mode = EWarpingEvaluationMode::Manual;
	OrientWarp->Node.RotationAxis = EAxis::Z;
	OrientWarp->Node.DistributedBoneOrientationAlpha = 1.0f;
	OrientWarp->Node.RotationInterpSpeed = 16.0f;
	OrientWarp->Node.SpineBones.Reset();
	for (const TCHAR* SpineName : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") })
	{
		FBoneReference Ref;
		Ref.BoneName = FName(SpineName);
		OrientWarp->Node.SpineBones.Add(Ref);
	}
	OrientWarp->Node.IKFootRootBone.BoneName = TEXT("ik_foot_root");
	OrientWarp->Node.IKFootBones.Reset();
	for (const TCHAR* FootName : { TEXT("ik_foot_l"), TEXT("ik_foot_r") })
	{
		FBoneReference Ref;
		Ref.BoneName = FName(FootName);
		OrientWarp->Node.IKFootBones.Add(Ref);
	}
	OrientWarp->NodePosX = -1640;
	OrientWarp->NodePosY = 140;
	SpawnNode(OrientWarp);

	UAnimGraphNode_ComponentToLocalSpace* CompToLocal = NewObject<UAnimGraphNode_ComponentToLocalSpace>(AdvGraph);
	CompToLocal->NodePosX = -1340;
	CompToLocal->NodePosY = 140;
	SpawnNode(CompToLocal);

	// Airborne Branch: Linked Anim Graph -> unmodified ABP_Quinn (Jump / Fall / Land)
	UAnimGraphNode_LinkedAnimGraph* LinkedQuinnAir = NewObject<UAnimGraphNode_LinkedAnimGraph>(AdvGraph);
	LinkedQuinnAir->Node.InstanceClass = QuinnAnimClass;
	LinkedQuinnAir->NodePosX = -1420;
	LinkedQuinnAir->NodePosY = -140;
	SpawnNode(LinkedQuinnAir);

	// Blend Poses by bool (bIsFalling ? Air ABP_Quinn : Ground 2D BlendSpace + OrientationWarping)
	UAnimGraphNode_BlendListByBool* AirGroundBlend = NewObject<UAnimGraphNode_BlendListByBool>(AdvGraph);
	AirGroundBlend->NodePosX = -1080;
	AirGroundBlend->NodePosY = 0;
	SpawnNode(AirGroundBlend);
	if (UEdGraphPin* TrueTimePin = AirGroundBlend->FindPin(TEXT("BlendTime_0")))
	{
		TrueTimePin->DefaultValue = TEXT("0.10");
	}
	if (UEdGraphPin* FalseTimePin = AirGroundBlend->FindPin(TEXT("BlendTime_1")))
	{
		FalseTimePin->DefaultValue = TEXT("0.10");
	}

	// Save Cached Pose: Locomotion
	UAnimGraphNode_SaveCachedPose* SaveLoco = NewObject<UAnimGraphNode_SaveCachedPose>(AdvGraph);
	SaveLoco->CacheName = TEXT("Locomotion");
	SaveLoco->NodePosX = -820;
	SaveLoco->NodePosY = 0;
	SpawnNode(SaveLoco);

	// Use Cached Pose (Base for Layered Blend)
	UAnimGraphNode_UseCachedPose* UseLocoBase = NewObject<UAnimGraphNode_UseCachedPose>(AdvGraph);
	UseLocoBase->SaveCachedPoseNode = SaveLoco;
	UseLocoBase->NodePosX = -620;
	UseLocoBase->NodePosY = -120;
	SpawnNode(UseLocoBase);

	// Use Cached Pose (Source for UpperBody Slot)
	UAnimGraphNode_UseCachedPose* UseLocoUpper = NewObject<UAnimGraphNode_UseCachedPose>(AdvGraph);
	UseLocoUpper->SaveCachedPoseNode = SaveLoco;
	UseLocoUpper->NodePosX = -820;
	UseLocoUpper->NodePosY = 180;
	SpawnNode(UseLocoUpper);

	// Slot: UpperBody (preserved cleanly for Auto-Attack & Ability montages)
	UAnimGraphNode_Slot* UpperSlot = NewObject<UAnimGraphNode_Slot>(AdvGraph);
	UpperSlot->Node.SlotName = TEXT("UpperBody");
	UpperSlot->NodePosX = -560;
	UpperSlot->NodePosY = 180;
	SpawnNode(UpperSlot);

	// Layered Blend Per Bone: UpperBody above spine_01 over Locomotion
	UAnimGraphNode_LayeredBoneBlend* LayeredBlend = NewObject<UAnimGraphNode_LayeredBoneBlend>(AdvGraph);
	LayeredBlend->Node.LayerSetup.SetNum(1);
	FBranchFilter SpineFilter;
	SpineFilter.BoneName = TEXT("spine_01");
	SpineFilter.BlendDepth = 0;
	LayeredBlend->Node.LayerSetup[0].BranchFilters.Add(SpineFilter);
	LayeredBlend->Node.bMeshSpaceRotationBlend = true;
	LayeredBlend->NodePosX = -260;
	LayeredBlend->NodePosY = 0;
	SpawnNode(LayeredBlend);

	// Slot: DefaultSlot (full-body Dodge Roll)
	UAnimGraphNode_Slot* FullBodySlot = NewObject<UAnimGraphNode_Slot>(AdvGraph);
	FullBodySlot->Node.SlotName = FAnimSlotGroup::DefaultSlotName;
	FullBodySlot->NodePosX = 40;
	FullBodySlot->NodePosY = 0;
	SpawnNode(FullBodySlot);

	AdvRoot->NodePosX = 320;
	AdvRoot->NodePosY = 0;

	// Wire variable getters into BlendSpace, OrientationWarping, and BlendListByBool
	UEdGraphPin* DirPin = SpawnVarGet(TEXT("LocomotionDirection"), -2480, 140);
	UEdGraphPin* SpeedPin = SpawnVarGet(TEXT("GroundSpeed"), -2480, 220);
	UEdGraphPin* WarpAnglePin = SpawnVarGet(TEXT("OrientationWarpingAngle"), -1900, 280);
	UEdGraphPin* IsFallingPin = SpawnVarGet(TEXT("bIsFalling"), -1340, -240);

	UEdGraphPin* BsXPin = BlendSpaceNode->FindPin(TEXT("X"));
	UEdGraphPin* BsYPin = BlendSpaceNode->FindPin(TEXT("Y"));
	UEdGraphPin* WarpInAnglePin = OrientWarp->FindPin(TEXT("OrientationAngle"));
	UEdGraphPin* BlendBoolPin = AirGroundBlend->FindPin(TEXT("bActiveValue"));
	UEdGraphPin* TruePosePin = FindPosePin(AirGroundBlend, EGPD_Input, TEXT("BlendPose_0"));
	UEdGraphPin* FalsePosePin = FindPosePin(AirGroundBlend, EGPD_Input, TEXT("BlendPose_1"));

	if (!DirPin || !SpeedPin || !WarpAnglePin || !IsFallingPin || !BsXPin || !BsYPin || !WarpInAnglePin || !BlendBoolPin || !TruePosePin || !FalsePosePin)
	{
		UE_LOG(LogTemp, Error, TEXT("EncounterAnimAssetBuilder: Failed to resolve ABP_Adventurer pins (Dir=%d Speed=%d Warp=%d Fall=%d BsX=%d BsY=%d WarpIn=%d Bool=%d TrueP=%d FalseP=%d)"),
			DirPin != nullptr, SpeedPin != nullptr, WarpAnglePin != nullptr, IsFallingPin != nullptr,
			BsXPin != nullptr, BsYPin != nullptr, WarpInAnglePin != nullptr, BlendBoolPin != nullptr,
			TruePosePin != nullptr, FalsePosePin != nullptr);
		return false;
	}

	DirPin->MakeLinkTo(BsXPin);
	SpeedPin->MakeLinkTo(BsYPin);
	WarpAnglePin->MakeLinkTo(WarpInAnglePin);
	IsFallingPin->MakeLinkTo(BlendBoolPin);

	// Wire Ground branch
	FindPosePin(BlendSpaceNode, EGPD_Output)->MakeLinkTo(FindPosePin(LocalToComp, EGPD_Input));
	FindPosePin(LocalToComp, EGPD_Output)->MakeLinkTo(FindPosePin(OrientWarp, EGPD_Input));
	FindPosePin(OrientWarp, EGPD_Output)->MakeLinkTo(FindPosePin(CompToLocal, EGPD_Input));

	// Wire Air/Ground switch -> Locomotion cache -> UpperBody blend -> DefaultSlot -> Root
	FindPosePin(LinkedQuinnAir, EGPD_Output)->MakeLinkTo(TruePosePin);
	FindPosePin(CompToLocal, EGPD_Output)->MakeLinkTo(FalsePosePin);
	FindPosePin(AirGroundBlend, EGPD_Output)->MakeLinkTo(FindPosePin(SaveLoco, EGPD_Input));

	FindPosePin(UseLocoBase, EGPD_Output)->MakeLinkTo(FindPosePin(LayeredBlend, EGPD_Input, TEXT("BasePose")));
	FindPosePin(UseLocoUpper, EGPD_Output)->MakeLinkTo(FindPosePin(UpperSlot, EGPD_Input));
	FindPosePin(UpperSlot, EGPD_Output)->MakeLinkTo(FindPosePin(LayeredBlend, EGPD_Input, TEXT("BlendPoses")));
	FindPosePin(LayeredBlend, EGPD_Output)->MakeLinkTo(FindPosePin(FullBodySlot, EGPD_Input));
	FindPosePin(FullBodySlot, EGPD_Output)->MakeLinkTo(FindPosePin(AdvRoot, EGPD_Input));

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AdventurerABP);
	FKismetEditorUtilities::CompileBlueprint(AdventurerABP);
	SaveAssetPackage(AdventurerABP);

	const bool bCompiledOk = AdventurerABP->GeneratedClass && AdventurerABP->GeneratedClass->IsChildOf(UAdventurerAnimInstance::StaticClass());
	UE_LOG(LogTemp, Display, TEXT("ADVENTURER_LOCOMOTION_ASSETS_BUILT BS=%d Samples=%d WalkBwd=%d RunBwd=%d ABP=%d"),
		LocomotionBS != nullptr, LocomotionBS->GetNumberOfBlendSamples(), WalkBwdSeq != nullptr, RunBwdSeq != nullptr, bCompiledOk);
	return LocomotionBS && WalkBwdSeq && RunBwdSeq && bCompiledOk;
#else
	return false;
#endif
}
