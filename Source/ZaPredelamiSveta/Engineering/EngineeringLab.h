#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "EngineeringLab.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UTextBlock;
class UBorder;
class UButton;
class UVerticalBox;
class UWidgetSwitcher;
class UScrollBox;
class APlayerController;
class AEngineeringDirector;

UENUM(BlueprintType)
enum class EEngineeringItem : uint8 { Metal, Gear, Fastener, Wire, Insulator, Drive, Cable };

UENUM(BlueprintType)
enum class EEngineeringRole : uint8 { Material, Saw, Workbench, Inspect, DriveSocket, CableSocket, Start };

// One instance per game session; survives OpenLevel without changing the project's GameInstance.
UCLASS()
class ZAPREDELAMISVETA_API UEngineeringProgress : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly) TMap<EEngineeringItem, int32> Inventory;
    UPROPERTY(BlueprintReadOnly) TSet<FName> Collected;
    UPROPERTY(BlueprintReadOnly) TArray<FString> Journal;
    UPROPERTY(BlueprintReadOnly) bool bInspected = false;
    UPROPERTY(BlueprintReadOnly) bool bDriveInstalled = false;
    UPROPERTY(BlueprintReadOnly) bool bCableInstalled = false;
    UPROPERTY(BlueprintReadOnly) bool bLabRunning = false;
    UPROPERTY(BlueprintReadOnly) bool bVisitedLab = false;
    bool bReturnPending = false;
    FVector OutdoorReturn = FVector::ZeroVector;
    FRotator OutdoorRotation = FRotator::ZeroRotator;
    bool bStorySaved = false;
    int32 StoryIndex = 0, StoryItem = 0, StoryQuality = 0, StoryAttempts = 0;
    bool bStoryWorks = false;
    FString StoryObjective;
    TArray<FName> StoryCompleted;
    int32 Count(EEngineeringItem Item) const;
    void Add(EEngineeringItem Item, int32 Amount);
    void Record(const FString& Entry);
    FString Objective() const;
    FString InventoryText() const;
    FString JournalText() const;
    static FString ItemName(EEngineeringItem Item);
};

UCLASS(Blueprintable)
class ZAPREDELAMISVETA_API AEngineeringObject : public AActor
{
    GENERATED_BODY()
public:
    AEngineeringObject();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") FName ObjectId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") EEngineeringRole ObjectRole = EEngineeringRole::Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") EEngineeringItem Item = EEngineeringItem::Metal;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") float InteractionRadius = 210.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Mesh;
};

UCLASS()
class ZAPREDELAMISVETA_API UEngineeringScreen : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    UPROPERTY(Transient) TObjectPtr<AEngineeringDirector> Director;
    void Refresh();
    void ShowMode(int32 Mode); // 0 gameplay, 1 workshop, 2 journal
private:
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ObjectiveText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StockText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> JournalText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
    UPROPERTY(Transient) TObjectPtr<UBorder> Hud;
    UPROPERTY(Transient) TObjectPtr<UBorder> Modal;
    UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Pages;
    UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> StationArt;
    UPROPERTY(Transient) TObjectPtr<UButton> CutButton;
    UPROPERTY(Transient) TObjectPtr<UButton> DriveButton;
    UPROPERTY(Transient) TObjectPtr<UButton> CableButton;
    UFUNCTION() void Cut();
    UFUNCTION() void Drive();
    UFUNCTION() void Cable();
    UFUNCTION() void Close();
};

UCLASS(Blueprintable)
class ZAPREDELAMISVETA_API AEngineeringDirector : public AActor
{
    GENERATED_BODY()
public:
    AEngineeringDirector();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") bool bInsideLaboratory = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") TSubclassOf<UUserWidget> WorkshopArt;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") TSubclassOf<UUserWidget> MachineArt;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UEngineeringProgress> Progress;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AEngineeringObject> Nearest;
    UPROPERTY(BlueprintReadOnly) int32 ScreenMode = 0;
    UPROPERTY(BlueprintReadOnly) bool bBusy = false;
    UPROPERTY(BlueprintReadOnly) FString Feedback;
    UFUNCTION(BlueprintCallable) bool TryInteract();
    UFUNCTION(BlueprintCallable) bool RequestRecipe(FName Recipe);
    UFUNCTION(BlueprintCallable) void ToggleJournal();
    UFUNCTION(BlueprintCallable) void CloseScreen();
    UFUNCTION(BlueprintPure) bool CanCraft(FName Recipe) const;
    UFUNCTION(BlueprintPure) FString Prompt() const;
private:
    friend class UEngineeringScreen;
    UPROPERTY(Transient) TObjectPtr<APlayerController> Player;
    UPROPERTY(Transient) TObjectPtr<UEngineeringScreen> Screen;
    UPROPERTY(Transient) TObjectPtr<AEngineeringObject> Station;
    UPROPERTY(Transient) TArray<TObjectPtr<AEngineeringObject>> Objects;
    float BusyElapsed = 0.f, UiElapsed = 0.f;
    FName PendingRecipe;
    bool bInitialized = false, bOwnLock = false;
    void Initialize();
    void SetMode(int32 Mode);
    void UpdateLock();
    void FindNearest();
    void FinishRecipe();
    void UpdateVisuals();
};

UCLASS(Blueprintable)
class ZAPREDELAMISVETA_API AEngineeringPortal : public AActor
{
    GENERATED_BODY()
public:
    AEngineeringPortal();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBoxComponent> Trigger;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") TSoftObjectPtr<UWorld> Destination;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") bool bEnteringLab = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Engineering") FVector ReturnPosition = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) bool bTravelling = false;
private:
    float Alive = 0.f;
};
