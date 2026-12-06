#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataAsset.h"
#include "Blueprint/UserWidget.h"
#include "StoryEpisode.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UTextBlock;
class UBorder;
class APlayerController;

UENUM(BlueprintType)
enum class EStoryStepType : uint8
{
    Dialogue, WaitInput, GiveControl, WaitArea, WaitInteraction, WaitAction, Delay, LaunchEvent, End
};

UENUM(BlueprintType)
enum class EStoryItemStage : uint8 { Empty, Raw, Sawn, Shaped, Installed };

USTRUCT(BlueprintType)
struct FStoryEpisodeStep
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EStoryStepType Type = EStoryStepType::Dialogue;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Chapter;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText Text;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Speaker;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName TargetId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ActionId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Condition;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName NextId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName FailureNextId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Seconds = 1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float Radius = 220.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLockMovement = false;
};

UCLASS(BlueprintType)
class ZAPREDELAMISVETA_API UStoryEpisodeSequence : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FStoryEpisodeStep> Steps;
};

UCLASS()
class ZAPREDELAMISVETA_API AStoryEpisodeInteractable : public AActor
{
    GENERATED_BODY()
public:
    AStoryEpisodeInteractable();
    virtual void OnConstruction(const FTransform& Transform) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Episode") FName InteractionId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Episode") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Episode") FVector Dimensions = FVector(80.f, 80.f, 100.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Episode") bool bInitiallyAvailable = true;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTextRenderComponent> Label;
    UFUNCTION(BlueprintCallable) void SetAvailable(bool bAvailable);
};

UCLASS()
class ZAPREDELAMISVETA_API UStoryEpisodeWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    void SetState(const FString& Objective, const FString& Speaker, const FString& Body, const FString& Hint, bool bDialogue);
private:
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ObjectiveText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeakerText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> HintText;
    UPROPERTY(Transient) TObjectPtr<UBorder> DialoguePanel;
    FString CachedObjective, CachedSpeaker, CachedBody, CachedHint;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FStoryEpisodeEvent, FName, EventId);

UCLASS(Blueprintable)
class ZAPREDELAMISVETA_API AStoryEpisodeDirector : public AActor
{
    GENERATED_BODY()
public:
    AStoryEpisodeDirector();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Episode") TObjectPtr<UStoryEpisodeSequence> Sequence;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") int32 CurrentStepIndex = INDEX_NONE;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") EStoryItemStage ItemStage = EStoryItemStage::Empty;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") int32 SampleQuality = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") int32 MachineAttempts = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") bool bMachineWorks = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") bool bEpisodeCompleted = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") bool bActionInProgress = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") bool bControlLocked = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") FString Objective;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") FString SequenceError;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Episode|State") TArray<FName> CompletedStepIds;
    UPROPERTY(BlueprintAssignable, Category="Episode") FStoryEpisodeEvent OnStoryEvent;
    UFUNCTION(BlueprintPure) FStoryEpisodeStep GetCurrentStep() const;
    UFUNCTION(BlueprintCallable) bool AdvanceDialogue();
    UFUNCTION(BlueprintCallable) bool TryInteract();
    // Existing gameplay systems may report a completed action; stale/wrong/out-of-range signals are rejected.
    UFUNCTION(BlueprintCallable) bool NotifyActionCompleted(FName ActionId);
private:
    UPROPERTY(Transient) TObjectPtr<APlayerController> Player;
    UPROPERTY(Transient) TObjectPtr<UStoryEpisodeWidget> Widget;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<AStoryEpisodeInteractable>> Targets;
    TMap<FName, int32> Labels;
    bool bInitialized = false;
    bool bSecondaryUnlocked = false;
    float StepElapsed = 0.f, ActionElapsed = 0.f, WidgetElapsed = 0.f;
    uint8 SavedMovementMode = 0, SavedCustomMode = 0;
    void InitializeEpisode();
    void EnterStep(int32 Index);
    void FinishStep();
    void SetControlLocked(bool bLocked);
    void RefreshWidget();
    bool IsInRange(const FStoryEpisodeStep& Step) const;
    bool CheckCondition(FName Condition) const;
    bool CanPerformAction(FName Action) const;
    bool ApplyAction(FName Action);
    int32 ResolveNext(const FStoryEpisodeStep& Step, int32 DefaultIndex) const;
};
