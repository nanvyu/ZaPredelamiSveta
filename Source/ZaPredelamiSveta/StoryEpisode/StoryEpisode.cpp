#include "StoryEpisode.h"
#include "Engineering/EngineeringLab.h"
#include "Engine/GameInstance.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ResearchPrototype/ResearchInteractionComponent.h"
#include "UObject/ConstructorHelpers.h"

AStoryEpisodeInteractable::AStoryEpisodeInteractable()
{
    PrimaryActorTick.bCanEverTick = false;
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProxyCube"));
    SetRootComponent(Mesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) Mesh->SetStaticMesh(Cube.Object);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TemporaryLabel"));
    Label->SetupAttachment(Mesh);
    Label->SetAbsolute(false, false, true);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(23.f);
    Label->SetTextRenderColor(FColor(245, 220, 160));
    Label->SetRelativeRotation(FRotator(55.f, 135.f, 0.f));
}

void AStoryEpisodeInteractable::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Mesh->SetWorldScale3D(Dimensions / 100.f);
    Label->SetText(DisplayName);
    Label->SetRelativeLocation(FVector(0, 0, 65.f));
}

void AStoryEpisodeInteractable::SetAvailable(bool bAvailable)
{
    SetActorHiddenInGame(!bAvailable);
    SetActorEnableCollision(bAvailable);
}

TSharedRef<SWidget> UStoryEpisodeWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
    if (!WidgetTree->RootWidget)
    {
        UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Root;
        auto MakeText = [this](int32 Size, FLinearColor Color)
        {
            UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
            FSlateFontInfo Font = Text->GetFont(); Font.Size = Size;
            Text->SetFont(Font); Text->SetColorAndOpacity(FSlateColor(Color));
            Text->SetAutoWrapText(true); Text->SetMinDesiredWidth(0.f);
            return Text;
        };
        UBorder* ObjectivePanel = WidgetTree->ConstructWidget<UBorder>();
        ObjectivePanel->SetBrushColor(FLinearColor(.025f, .03f, .04f, .9f));
        ObjectivePanel->SetPadding(FMargin(14.f));
        UCanvasPanelSlot* Top = Root->AddChildToCanvas(ObjectivePanel);
        Top->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
        Top->SetOffsets(FMargin(24.f, 18.f, 24.f, 115.f));
        ObjectiveText = MakeText(16, FLinearColor(.95f, .94f, .86f));
        ObjectivePanel->SetContent(ObjectiveText);
        DialoguePanel = WidgetTree->ConstructWidget<UBorder>();
        DialoguePanel->SetBrushColor(FLinearColor(.012f, .016f, .025f, .96f));
        DialoguePanel->SetPadding(FMargin(20.f, 14.f));
        UCanvasPanelSlot* Bottom = Root->AddChildToCanvas(DialoguePanel);
        Bottom->SetAnchors(FAnchors(0.f, .50f, 1.f, 1.f));
        Bottom->SetOffsets(FMargin(24.f, 0.f, 24.f, 22.f));
        UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
        DialoguePanel->SetContent(Lines);
        SpeakerText = MakeText(20, FLinearColor(1.f, .73f, .32f));
        BodyText = MakeText(20, FLinearColor::White);
        HintText = MakeText(16, FLinearColor(.68f, .76f, .83f));
        Lines->AddChildToVerticalBox(SpeakerText);
        Lines->AddChildToVerticalBox(BodyText);
        Lines->AddChildToVerticalBox(HintText);
        Root->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    return Super::RebuildWidget();
}

void UStoryEpisodeWidget::SetState(const FString& Task, const FString& Speaker, const FString& Body, const FString& Hint, bool bDialogue)
{
    if (!ObjectiveText) return;
    if (Task != CachedObjective) { ObjectiveText->SetText(FText::FromString(Task)); CachedObjective = Task; }
    if (Speaker != CachedSpeaker) { SpeakerText->SetText(FText::FromString(Speaker)); CachedSpeaker = Speaker; }
    if (Body != CachedBody) { BodyText->SetText(FText::FromString(Body)); CachedBody = Body; }
    if (Hint != CachedHint) { HintText->SetText(FText::FromString(Hint)); CachedHint = Hint; }
    DialoguePanel->SetVisibility(bDialogue ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

AStoryEpisodeDirector::AStoryEpisodeDirector()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AStoryEpisodeDirector::BeginPlay()
{
    Super::BeginPlay();
}

FStoryEpisodeStep AStoryEpisodeDirector::GetCurrentStep() const
{
    return Sequence && Sequence->Steps.IsValidIndex(CurrentStepIndex) ? Sequence->Steps[CurrentStepIndex] : FStoryEpisodeStep();
}

void AStoryEpisodeDirector::InitializeEpisode()
{
    Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->GetPawn()) return;
    bInitialized = true;
    if (UResearchInteractionComponent* OldPrototype = Player->GetPawn()->FindComponentByClass<UResearchInteractionComponent>())
        OldPrototype->SetComponentTickEnabled(false);
    if (GEngine) GEngine->ClearOnScreenDebugMessages();
    for (TActorIterator<AStoryEpisodeInteractable> It(GetWorld()); It; ++It)
    {
        if (Targets.Contains(It->InteractionId)) SequenceError = TEXT("Duplicate interaction id: ") + It->InteractionId.ToString();
        Targets.Add(It->InteractionId, *It);
        It->SetAvailable(It->bInitiallyAvailable);
    }
    if (!Sequence || Sequence->Steps.IsEmpty()) SequenceError = TEXT("Episode sequence is missing or empty.");
    if (Sequence)
    {
        for (int32 I = 0; I < Sequence->Steps.Num(); ++I)
        {
            const FStoryEpisodeStep& S = Sequence->Steps[I];
            if (S.Id.IsNone() || Labels.Contains(S.Id)) SequenceError = TEXT("Missing or duplicate step id: ") + S.Id.ToString();
            Labels.Add(S.Id, I);
        }
        for (const FStoryEpisodeStep& S : Sequence->Steps)
        {
            if ((!S.NextId.IsNone() && !Labels.Contains(S.NextId)) || (!S.FailureNextId.IsNone() && !Labels.Contains(S.FailureNextId))) SequenceError = TEXT("Unknown destination in step: ") + S.Id.ToString();
            if ((S.Type == EStoryStepType::WaitArea || S.Type == EStoryStepType::WaitInteraction || S.Type == EStoryStepType::WaitAction) && !Targets.Contains(S.TargetId)) SequenceError = TEXT("Missing target: ") + S.TargetId.ToString();
        }
    }
    Widget = CreateWidget<UStoryEpisodeWidget>(Player, UStoryEpisodeWidget::StaticClass());
    if (Widget) Widget->AddToViewport(100);
    if (!SequenceError.IsEmpty()) { UE_LOG(LogTemp, Error, TEXT("Story episode: %s"), *SequenceError); RefreshWidget(); return; }
    if (auto* State = GetGameInstance()->GetSubsystem<UEngineeringProgress>(); State && State->bStorySaved && Sequence->Steps.IsValidIndex(State->StoryIndex))
    {
        ItemStage = EStoryItemStage(State->StoryItem); SampleQuality = State->StoryQuality; MachineAttempts = State->StoryAttempts;
        bMachineWorks = State->bStoryWorks; Objective = State->StoryObjective; CompletedStepIds = State->StoryCompleted;
        bSecondaryUnlocked = MachineAttempts > 0;
        for (auto& Pair : Targets)
        {
            if (Pair.Key == TEXT("SampleFirst")) Pair.Value->SetAvailable(SampleQuality == 0 && MachineAttempts == 0);
            if (Pair.Key == TEXT("SampleSecond")) Pair.Value->SetAvailable(bSecondaryUnlocked && SampleQuality != 2);
        }
        EnterStep(State->StoryIndex);
    }
    else EnterStep(0);
}

void AStoryEpisodeDirector::SetControlLocked(bool bLocked)
{
    if (bControlLocked == bLocked || !Player) return;
    bControlLocked = bLocked;
    Player->SetIgnoreMoveInput(bLocked);
    if (ACharacter* Character = Cast<ACharacter>(Player->GetPawn()))
    {
        UCharacterMovementComponent* Move = Character->GetCharacterMovement();
        if (bLocked)
        {
            SavedMovementMode = uint8(Move->MovementMode); SavedCustomMode = Move->CustomMovementMode;
            Character->StopJumping(); Move->StopMovementImmediately(); Move->DisableMovement();
        }
        else Move->SetMovementMode(EMovementMode(SavedMovementMode), SavedCustomMode);
    }
}

bool AStoryEpisodeDirector::CheckCondition(FName Condition) const
{
    if (Condition.IsNone()) return true;
    if (Condition == TEXT("MachineWorks")) return bMachineWorks;
    if (Condition == TEXT("SecondaryUnlocked")) return bSecondaryUnlocked;
    if (Condition == TEXT("HasRaw")) return ItemStage == EStoryItemStage::Raw;
    if (Condition == TEXT("HasShapedPart")) return ItemStage == EStoryItemStage::Shaped;
    return false;
}

int32 AStoryEpisodeDirector::ResolveNext(const FStoryEpisodeStep& S, int32 DefaultIndex) const
{
    const FName Destination = CheckCondition(S.Condition) ? S.NextId : S.FailureNextId;
    if (Destination.IsNone()) return DefaultIndex;
    const int32* Found = Labels.Find(Destination);
    return Found ? *Found : INDEX_NONE;
}

void AStoryEpisodeDirector::EnterStep(int32 Index)
{
    for (int32 Automatic = 0; Automatic < 64; ++Automatic)
    {
        if (!Sequence || !Sequence->Steps.IsValidIndex(Index))
        {
            SequenceError = TEXT("The episode reached an invalid step."); SetControlLocked(false); RefreshWidget(); return;
        }
        CurrentStepIndex = Index; StepElapsed = 0; ActionElapsed = 0; bActionInProgress = false;
        const FStoryEpisodeStep S = GetCurrentStep();
        UE_LOG(LogTemp, Display, TEXT("STORY_STEP %s"), *S.Id.ToString());
        if (S.Type == EStoryStepType::End)
        {
            bEpisodeCompleted = true; Objective = S.Text.ToString(); SetControlLocked(false); RefreshWidget(); return;
        }
        if (S.Type == EStoryStepType::GiveControl) Objective = S.Text.ToString();
        if (S.Type == EStoryStepType::LaunchEvent)
        {
            if (S.ActionId == TEXT("UnlockSecondarySample"))
            {
                bSecondaryUnlocked = true;
                if (TObjectPtr<AStoryEpisodeInteractable>* Target = Targets.Find(TEXT("SampleSecond"))) (*Target)->SetAvailable(true);
            }
            OnStoryEvent.Broadcast(S.ActionId);
        }
        if (S.Type == EStoryStepType::GiveControl || S.Type == EStoryStepType::LaunchEvent)
        {
            SetControlLocked(false); CompletedStepIds.Add(S.Id); Index = ResolveNext(S, Index + 1); continue;
        }
        SetControlLocked(S.Type == EStoryStepType::Dialogue || S.Type == EStoryStepType::WaitInput || S.bLockMovement);
        RefreshWidget(); return;
    }
    SequenceError = TEXT("Automatic step cycle detected."); SetControlLocked(false); RefreshWidget();
}

void AStoryEpisodeDirector::FinishStep()
{
    const FStoryEpisodeStep S = GetCurrentStep();
    CompletedStepIds.Add(S.Id);
    EnterStep(ResolveNext(S, CurrentStepIndex + 1));
}

bool AStoryEpisodeDirector::AdvanceDialogue()
{
    if (!bInitialized || bEpisodeCompleted || !SequenceError.IsEmpty()) return false;
    const EStoryStepType Type = GetCurrentStep().Type;
    if ((Type != EStoryStepType::Dialogue && Type != EStoryStepType::WaitInput) || StepElapsed < .12f) return false;
    FinishStep(); return true;
}

bool AStoryEpisodeDirector::IsInRange(const FStoryEpisodeStep& S) const
{
    const TObjectPtr<AStoryEpisodeInteractable>* T = Targets.Find(S.TargetId);
    if (!T || !IsValid(T->Get()) || !Player || !Player->GetPawn()) return false;
    const FVector P = Player->GetPawn()->GetActorLocation(), Target = (*T)->GetActorLocation();
    return FVector::DistSquared2D(P, Target) <= FMath::Square(S.Radius) && FMath::Abs(P.Z - Target.Z) < 230.f;
}

bool AStoryEpisodeDirector::CanPerformAction(FName Action) const
{
    if (Action == TEXT("CollectFirst")) return ItemStage == EStoryItemStage::Empty && MachineAttempts == 0;
    if (Action == TEXT("CollectSecond")) return ItemStage == EStoryItemStage::Empty && bSecondaryUnlocked && MachineAttempts == 1;
    if (Action == TEXT("Saw")) return ItemStage == EStoryItemStage::Raw;
    if (Action == TEXT("Hammer")) return ItemStage == EStoryItemStage::Sawn;
    if (Action == TEXT("Install")) return ItemStage == EStoryItemStage::Shaped;
    if (Action == TEXT("StartMachine")) return ItemStage == EStoryItemStage::Installed;
    return Action.IsNone();
}

bool AStoryEpisodeDirector::ApplyAction(FName Action)
{
    if (!CanPerformAction(Action)) return false;
    if (Action == TEXT("CollectFirst") || Action == TEXT("CollectSecond"))
    {
        SampleQuality = Action == TEXT("CollectFirst") ? 1 : 2; ItemStage = EStoryItemStage::Raw;
        if (TObjectPtr<AStoryEpisodeInteractable>* Target = Targets.Find(GetCurrentStep().TargetId)) (*Target)->SetAvailable(false);
    }
    else if (Action == TEXT("Saw")) ItemStage = EStoryItemStage::Sawn;
    else if (Action == TEXT("Hammer")) ItemStage = EStoryItemStage::Shaped;
    else if (Action == TEXT("Install")) ItemStage = EStoryItemStage::Installed;
    else if (Action == TEXT("StartMachine"))
    {
        ++MachineAttempts; bMachineWorks = SampleQuality == 2;
        if (!bMachineWorks) { ItemStage = EStoryItemStage::Empty; SampleQuality = 0; }
    }
    OnStoryEvent.Broadcast(Action); return true;
}

bool AStoryEpisodeDirector::TryInteract()
{
    if (!bInitialized || bEpisodeCompleted || !SequenceError.IsEmpty() || bControlLocked) return false;
    const FStoryEpisodeStep S = GetCurrentStep();
    if (!IsInRange(S)) return false;
    if (S.Type == EStoryStepType::WaitInteraction)
    {
        if (!ApplyAction(S.ActionId)) return false;
        FinishStep(); return true;
    }
    if (S.Type == EStoryStepType::WaitAction && !bActionInProgress && CanPerformAction(S.ActionId))
    {
        bActionInProgress = true; ActionElapsed = 0.f; SetControlLocked(true); RefreshWidget(); return true;
    }
    return false;
}

bool AStoryEpisodeDirector::NotifyActionCompleted(FName ActionId)
{
    if (!bInitialized || bEpisodeCompleted || !SequenceError.IsEmpty()) return false;
    const FStoryEpisodeStep S = GetCurrentStep();
    if (S.Type != EStoryStepType::WaitAction || S.ActionId != ActionId || !IsInRange(S) || !CanPerformAction(ActionId)) return false;
    if (!ApplyAction(ActionId)) return false;
    FinishStep(); return true;
}

void AStoryEpisodeDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bInitialized) { InitializeEpisode(); return; }
    if (bEpisodeCompleted || !SequenceError.IsEmpty()) return;
    StepElapsed += DeltaSeconds;
    const FStoryEpisodeStep S = GetCurrentStep();
    if (S.Type == EStoryStepType::Dialogue || S.Type == EStoryStepType::WaitInput)
    {
        if (Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Enter)) AdvanceDialogue();
    }
    else if (S.Type == EStoryStepType::WaitArea && IsInRange(S)) FinishStep();
    else if (S.Type == EStoryStepType::Delay && StepElapsed >= S.Seconds) FinishStep();
    else if (S.Type == EStoryStepType::WaitInteraction || S.Type == EStoryStepType::WaitAction)
    {
        if (bActionInProgress)
        {
            ActionElapsed += DeltaSeconds;
            if (ActionElapsed >= S.Seconds) NotifyActionCompleted(S.ActionId);
        }
        else if (Player->WasInputKeyJustPressed(EKeys::E)) TryInteract();
    }
    const FStoryEpisodeStep Active = GetCurrentStep();
    if (!bControlLocked && !Active.TargetId.IsNone())
    {
        if (const TObjectPtr<AStoryEpisodeInteractable>* Target = Targets.Find(Active.TargetId))
        {
            const FVector P = (*Target)->GetActorLocation();
            DrawDebugDirectionalArrow(GetWorld(), P + FVector(0, 0, 260), P + FVector(0, 0, 150), 25, FColor::Yellow, false, 0, 0, 3);
        }
    }
    WidgetElapsed += DeltaSeconds;
    if (WidgetElapsed >= .1f) { WidgetElapsed = 0; RefreshWidget(); }
}

void AStoryEpisodeDirector::RefreshWidget()
{
    if (!Widget) return;
    const FStoryEpisodeStep S = GetCurrentStep();
    FString Inventory;
    switch (ItemStage)
    {
        case EStoryItemStage::Raw: Inventory = TEXT("С собой: найденный материал"); break;
        case EStoryItemStage::Sawn: Inventory = TEXT("С собой: очищенная заготовка"); break;
        case EStoryItemStage::Shaped: Inventory = TEXT("С собой: сформированная деталь"); break;
        case EStoryItemStage::Installed: Inventory = TEXT("Деталь установлена в щиток"); break;
        default: Inventory = TEXT("С собой: ничего"); break;
    }
    const bool bDialogue = S.Type == EStoryStepType::Dialogue || S.Type == EStoryStepType::WaitInput;
    FString Task = S.Chapter.ToString() + TEXT("\n") + Objective + TEXT("\n") + Inventory;
    if (!SequenceError.IsEmpty()) Task = TEXT("Ошибка сценария: ") + SequenceError;
    if (!bDialogue && !bEpisodeCompleted && !S.TargetId.IsNone())
    {
        if (const TObjectPtr<AStoryEpisodeInteractable>* T = Targets.Find(S.TargetId))
        {
            const float Distance = Player && Player->GetPawn() ? FVector::Dist2D(Player->GetPawn()->GetActorLocation(), (*T)->GetActorLocation()) / 100.f : 0.f;
            Task += FString::Printf(TEXT("   |   %s: %.0f м"), *(*T)->DisplayName.ToString(), Distance);
            if (S.Type == EStoryStepType::WaitInteraction || S.Type == EStoryStepType::WaitAction) Task += TEXT("   [E]");
        }
    }
    if (bActionInProgress) Task += FString::Printf(TEXT("\nОбработка: %d%%"), FMath::Clamp(FMath::RoundToInt(100.f * ActionElapsed / FMath::Max(.01f, S.Seconds)), 0, 100));
    Widget->SetState(Task, S.Speaker.ToString(), S.Text.ToString(), TEXT("Пробел / Enter — продолжить"), bDialogue);
}

void AStoryEpisodeDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    SetControlLocked(false);
    if (Widget) Widget->RemoveFromParent();
    Super::EndPlay(EndPlayReason);
}
