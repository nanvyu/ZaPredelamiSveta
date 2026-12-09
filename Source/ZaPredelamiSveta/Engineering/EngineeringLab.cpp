#include "EngineeringLab.h"
#include "Engine/GameInstance.h"
#include "StoryEpisode/StoryEpisode.h"
#include "ResearchPrototype/ResearchInteractionComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

int32 UEngineeringProgress::Count(EEngineeringItem Item) const { const int32* N = Inventory.Find(Item); return N ? *N : 0; }
void UEngineeringProgress::Add(EEngineeringItem Item, int32 Amount) { Inventory.FindOrAdd(Item) = FMath::Max(0, Count(Item) + Amount); }
void UEngineeringProgress::Record(const FString& Entry) { if (!Journal.Contains(Entry)) Journal.Add(Entry); }
FString UEngineeringProgress::ItemName(EEngineeringItem Item)
{
    switch(Item)
    {
    case EEngineeringItem::Metal: return TEXT("Металлическая заготовка");
    case EEngineeringItem::Gear: return TEXT("Шестерня");
    case EEngineeringItem::Fastener: return TEXT("Крепёж");
    case EEngineeringItem::Wire: return TEXT("Провод");
    case EEngineeringItem::Insulator: return TEXT("Изолятор");
    case EEngineeringItem::Drive: return TEXT("Приводной узел");
    default: return TEXT("Силовой кабель");
    }
}
FString UEngineeringProgress::Objective() const
{
    if(bLabRunning) return TEXT("Лабораторная установка работает. Можно вернуться наружу.");
    if(!bInspected) return TEXT("Осмотрите лабораторную установку.");
    if(!bDriveInstalled)
    {
        if(Count(EEngineeringItem::Drive)) return TEXT("Установите привод в левый разъём установки.");
        if(!Count(EEngineeringItem::Gear)) return Count(EEngineeringItem::Metal) ? TEXT("Изготовьте шестерню на станке слева.") : TEXT("Найдите металлическую заготовку для привода.");
        return Count(EEngineeringItem::Fastener) ? TEXT("Соедините шестерню и крепёж на верстаке.") : TEXT("Найдите крепёж для приводного узла.");
    }
    if(!bCableInstalled)
    {
        if(Count(EEngineeringItem::Cable)) return TEXT("Подключите кабель к правому разъёму установки.");
        if(!Count(EEngineeringItem::Wire)) return TEXT("Найдите провод в правой части лаборатории.");
        if(!Count(EEngineeringItem::Insulator)) return TEXT("Найдите изолятор в заросшей секции.");
        return TEXT("Соберите силовой кабель из провода и изолятора на верстаке.");
    }
    return TEXT("Оба узла установлены. Запустите установку с центрального пульта.");
}
FString UEngineeringProgress::InventoryText() const
{
    FString Result;
    for(int32 I=0;I<=int32(EEngineeringItem::Cable);++I)
    {
        const auto Item=EEngineeringItem(I);
        if(Count(Item)>0) Result += FString::Printf(TEXT("%s: %d\n"), *ItemName(Item), Count(Item));
    }
    return Result.IsEmpty()?TEXT("С собой пока нет материалов."):Result;
}
FString UEngineeringProgress::JournalText() const
{
    FString Result = Objective() + TEXT("\n\n") + InventoryText() + TEXT("\n");
    for(const FString& Entry:Journal) Result += TEXT("• ") + Entry + TEXT("\n\n");
    return Result;
}

AEngineeringObject::AEngineeringObject()
{
    PrimaryActorTick.bCanEverTick=false;
    Mesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EngineeringMesh")); SetRootComponent(Mesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(Cube.Succeeded()) Mesh->SetStaticMesh(Cube.Object);
    Mesh->SetCollisionProfileName(TEXT("NoCollision"));
}

TSharedRef<SWidget> UEngineeringScreen::RebuildWidget()
{
    if(!WidgetTree) WidgetTree=NewObject<UWidgetTree>(this);
    if(!WidgetTree->RootWidget)
    {
        auto* Root=WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget=Root;
        auto Text=[this](const FString& S,int32 Size,FLinearColor C=FLinearColor(.91f,.93f,.89f,1.f))
        {
            auto* W=WidgetTree->ConstructWidget<UTextBlock>(); W->SetText(FText::FromString(S));
            auto F=W->GetFont(); F.Size=Size; W->SetFont(F); W->SetAutoWrapText(true); W->SetColorAndOpacity(FSlateColor(C)); return W;
        };
        Hud=WidgetTree->ConstructWidget<UBorder>(); Hud->SetBrushColor(FLinearColor(.025f,.055f,.065f,.9f)); Hud->SetPadding(FMargin(18));
        auto* H=Root->AddChildToCanvas(Hud); H->SetAnchors(FAnchors(0,0,1,0)); H->SetOffsets(FMargin(24,18,24,128));
        auto* HudLines=WidgetTree->ConstructWidget<UVerticalBox>(); Hud->SetContent(HudLines);
        ObjectiveText=Text(TEXT(""),20); HudLines->AddChild(ObjectiveText);
        PromptText=Text(TEXT(""),17,FLinearColor(.77f,.88f,.7f,1)); HudLines->AddChild(PromptText);
        Modal=WidgetTree->ConstructWidget<UBorder>(); Modal->SetBrushColor(FLinearColor(.022f,.036f,.045f,.98f)); Modal->SetPadding(FMargin(28));
        auto* M=Root->AddChildToCanvas(Modal); M->SetAnchors(FAnchors(.07f,.13f,.93f,.94f)); M->SetOffsets(FMargin(0));
        auto* Column=WidgetTree->ConstructWidget<UVerticalBox>(); Modal->SetContent(Column);
        auto* CloseButton=WidgetTree->ConstructWidget<UButton>(); CloseButton->SetContent(Text(TEXT("Вернуться — Tab / J"),19)); CloseButton->OnClicked.AddDynamic(this,&UEngineeringScreen::Close);
        Column->AddChildToVerticalBox(CloseButton)->SetPadding(FMargin(0,0,0,15));
        Pages=WidgetTree->ConstructWidget<UWidgetSwitcher>(); Column->AddChildToVerticalBox(Pages)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Workshop=WidgetTree->ConstructWidget<UHorizontalBox>(); Pages->AddChild(Workshop);
        StationArt=WidgetTree->ConstructWidget<UWidgetSwitcher>();
        Workshop->AddChildToHorizontalBox(StationArt)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        for(int32 I=0;I<2;++I)
        {
            auto* Scale=WidgetTree->ConstructWidget<UScaleBox>(); StationArt->AddChild(Scale);
            auto* Size=WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(1000); Size->SetHeightOverride(700); Scale->SetContent(Size);
            TSubclassOf<UUserWidget> Art=Director?(I==0?Director->WorkshopArt:Director->MachineArt):nullptr;
            if(Art) { auto* W=CreateWidget<UUserWidget>(GetOwningPlayer(),Art); if(W) { W->SetVisibility(ESlateVisibility::HitTestInvisible); Size->SetContent(W); } }
        }
        auto* RightSize=WidgetTree->ConstructWidget<USizeBox>(); RightSize->SetWidthOverride(430); Workshop->AddChildToHorizontalBox(RightSize)->SetPadding(FMargin(24,0,0,0));
        auto* Right=WidgetTree->ConstructWidget<UVerticalBox>(); RightSize->SetContent(Right);
        StockText=Text(TEXT(""),21); Right->AddChildToVerticalBox(StockText)->SetPadding(FMargin(0,0,0,18));
        auto Button=[this,Right,Text](const FString& S)
        {
            auto* B=WidgetTree->ConstructWidget<UButton>(); B->SetBackgroundColor(FLinearColor(.17f,.3f,.28f,1));
            auto* Label=Text(S,19); B->SetContent(Label); Right->AddChildToVerticalBox(B)->SetPadding(FMargin(0,0,0,14)); return B;
        };
        CutButton=Button(TEXT("Изготовить шестерню\n1 заготовка → 1 шестерня")); CutButton->OnClicked.AddDynamic(this,&UEngineeringScreen::Cut);
        DriveButton=Button(TEXT("Собрать привод\nШестерня + крепёж")); DriveButton->OnClicked.AddDynamic(this,&UEngineeringScreen::Drive);
        CableButton=Button(TEXT("Собрать кабель\nПровод + изолятор")); CableButton->OnClicked.AddDynamic(this,&UEngineeringScreen::Cable);
        MessageText=Text(TEXT(""),18,FLinearColor(.9f,.8f,.55f,1)); Right->AddChild(MessageText);
        auto* JournalScroll=WidgetTree->ConstructWidget<UScrollBox>(); Pages->AddChild(JournalScroll);
        JournalText=Text(TEXT(""),23); JournalScroll->AddChild(JournalText);
    }
    auto Result=Super::RebuildWidget(); ShowMode(0); return Result;
}
void UEngineeringScreen::ShowMode(int32 Mode)
{
    if(!Modal) return;
    Modal->SetVisibility(Mode?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    Pages->SetActiveWidgetIndex(Mode==2?1:0);
    Hud->SetVisibility(Director && Director->bInsideLaboratory && Mode==0?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
}
void UEngineeringScreen::Refresh()
{
    if(!Director || !Director->Progress || !ObjectiveText) return;
    auto* P=Director->Progress;
    ObjectiveText->SetText(FText::FromString(P->Objective())); PromptText->SetText(FText::FromString(Director->Prompt()));
    StockText->SetText(FText::FromString(P->InventoryText())); JournalText->SetText(FText::FromString(P->JournalText()));
    MessageText->SetText(FText::FromString(Director->Feedback));
    CutButton->SetIsEnabled(Director->CanCraft(TEXT("CutGear")) && !Director->bBusy);
    DriveButton->SetIsEnabled(Director->CanCraft(TEXT("AssembleDrive")) && !Director->bBusy);
    CableButton->SetIsEnabled(Director->CanCraft(TEXT("AssembleCable")) && !Director->bBusy);
    const bool bSaw=Director->Station && Director->Station->Role==EEngineeringRole::Saw;
    StationArt->SetActiveWidgetIndex(bSaw?0:1);
    CutButton->SetVisibility(bSaw?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    DriveButton->SetVisibility(bSaw?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    CableButton->SetVisibility(bSaw?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    ShowMode(Director->ScreenMode);
}
void UEngineeringScreen::Cut(){ if(Director)Director->RequestRecipe(TEXT("CutGear")); }
void UEngineeringScreen::Drive(){ if(Director)Director->RequestRecipe(TEXT("AssembleDrive")); }
void UEngineeringScreen::Cable(){ if(Director)Director->RequestRecipe(TEXT("AssembleCable")); }
void UEngineeringScreen::Close(){ if(Director)Director->CloseScreen(); }

AEngineeringDirector::AEngineeringDirector(){ PrimaryActorTick.bCanEverTick=true; }
void AEngineeringDirector::Initialize()
{
    Player=GetWorld()->GetFirstPlayerController(); if(!Player || !Player->GetPawn())return;
    Progress=GetGameInstance()->GetSubsystem<UEngineeringProgress>(); if(!Progress)return;
    if(bInsideLaboratory)
    {
        if(auto* Old=Player->GetPawn()->FindComponentByClass<UResearchInteractionComponent>())Old->SetComponentTickEnabled(false);
        if(auto* Arm=Player->GetPawn()->FindComponentByClass<USpringArmComponent>())
        { Arm->TargetArmLength=2900; Arm->bDoCollisionTest=false; Arm->bUsePawnControlRotation=false; Arm->SetUsingAbsoluteRotation(true); Arm->SetWorldRotation(FRotator(-55,90,0)); }
        if(auto* Camera=Player->GetPawn()->FindComponentByClass<UCameraComponent>())Camera->SetFieldOfView(50);
        if(!Progress->bVisitedLab){Progress->bVisitedLab=true;Progress->Record(TEXT("Вошёл в лабораторию. Нужно осмотреть центральную установку."));}
    }
    else if(Progress->bReturnPending)
    {
        Player->GetPawn()->SetActorLocationAndRotation(Progress->OutdoorReturn,Progress->OutdoorRotation,false,nullptr,ETeleportType::TeleportPhysics);
        Progress->bReturnPending=false;
    }
    for(TActorIterator<AEngineeringObject> It(GetWorld());It;++It)Objects.Add(*It);
    Screen=CreateWidget<UEngineeringScreen>(Player,UEngineeringScreen::StaticClass()); Screen->Director=this; Screen->AddToViewport(120);
    if(GEngine)GEngine->ClearOnScreenDebugMessages(); bInitialized=true; UpdateVisuals();
}
void AEngineeringDirector::UpdateLock()
{
    if(!Player)return;
    const bool Want=bBusy || ScreenMode!=0;
    if(Want==bOwnLock)return;
    bOwnLock=Want;Player->SetIgnoreMoveInput(Want);Player->SetIgnoreLookInput(Want);
    if(Want) if(auto* C=Cast<ACharacter>(Player->GetPawn())){C->StopJumping();C->GetCharacterMovement()->StopMovementImmediately();}
}
void AEngineeringDirector::SetMode(int32 Mode)
{
    ScreenMode=Mode; UpdateLock(); Player->bShowMouseCursor=Mode!=0;
    if(Mode){FInputModeGameAndUI Input;Input.SetHideCursorDuringCapture(false);Player->SetInputMode(Input);}
    else{FInputModeGameOnly Input;Player->SetInputMode(Input);}
    if(Screen){Screen->ShowMode(Mode);Screen->Refresh();}
}
void AEngineeringDirector::CloseScreen(){ SetMode(0); }
void AEngineeringDirector::ToggleJournal()
{
    if(!bInitialized)return;
    for(TActorIterator<AStoryEpisodeDirector> It(GetWorld());It;++It)if(It->bControlLocked)return;
    SetMode(ScreenMode==2?0:2);
}
void AEngineeringDirector::FindNearest()
{
    Nearest=nullptr;float Best=MAX_flt;const FVector P=Player->GetPawn()->GetActorLocation();
    for(auto* O:Objects)if(IsValid(O) && !O->IsHidden())
    {
        const float D=FVector::Dist2D(P,O->GetActorLocation());
        if(D<Best && D<=O->InteractionRadius && FMath::Abs(P.Z-O->GetActorLocation().Z)<230){Best=D;Nearest=O;}
    }
}
FString AEngineeringDirector::Prompt() const
{
    if(bBusy)return TEXT("Изготовление детали…");
    if(!Feedback.IsEmpty())return (Nearest ? FString::Printf(TEXT("E — %s\n"),*Nearest->DisplayName.ToString()) : FString()) + Feedback + TEXT("   J — журнал");
    return Nearest?FString::Printf(TEXT("E — %s     J — журнал"),*Nearest->DisplayName.ToString()):TEXT("WASD — движение    E — взаимодействие    J — журнал");
}
bool AEngineeringDirector::CanCraft(FName Recipe) const
{
    if(!Progress || !Progress->bInspected || !Station || !Player || !Player->GetPawn())return false;
    if(FVector::Dist2D(Station->GetActorLocation(),Player->GetPawn()->GetActorLocation())>Station->InteractionRadius)return false;
    if(Recipe==TEXT("CutGear"))return Station->Role==EEngineeringRole::Saw && Progress->Count(EEngineeringItem::Metal)>0;
    if(Station->Role!=EEngineeringRole::Workbench)return false;
    if(Recipe==TEXT("AssembleDrive"))return Progress->Count(EEngineeringItem::Gear)>0 && Progress->Count(EEngineeringItem::Fastener)>0;
    if(Recipe==TEXT("AssembleCable"))return Progress->Count(EEngineeringItem::Wire)>0 && Progress->Count(EEngineeringItem::Insulator)>0;
    return false;
}
bool AEngineeringDirector::RequestRecipe(FName Recipe)
{
    if(ScreenMode!=1 || bBusy || !CanCraft(Recipe))return false;
    PendingRecipe=Recipe;bBusy=true;BusyElapsed=0;Feedback=TEXT("Изготовление детали…");UpdateLock();if(Screen)Screen->Refresh();return true;
}
void AEngineeringDirector::FinishRecipe()
{
    if(CanCraft(PendingRecipe))
    {
        if(PendingRecipe==TEXT("CutGear")){Progress->Add(EEngineeringItem::Metal,-1);Progress->Add(EEngineeringItem::Gear,1);Feedback=TEXT("Шестерня изготовлена. Соедините её с крепежом на верстаке.");}
        else if(PendingRecipe==TEXT("AssembleDrive")){Progress->Add(EEngineeringItem::Gear,-1);Progress->Add(EEngineeringItem::Fastener,-1);Progress->Add(EEngineeringItem::Drive,1);Feedback=TEXT("Приводной узел собран. Его можно установить в левый разъём.");}
        else if(PendingRecipe==TEXT("AssembleCable")){Progress->Add(EEngineeringItem::Wire,-1);Progress->Add(EEngineeringItem::Insulator,-1);Progress->Add(EEngineeringItem::Cable,1);Feedback=TEXT("Силовой кабель собран. Подключите его к правому разъёму.");}
        Progress->Record(Feedback);
    }
    else Feedback=TEXT("Не удалось изготовить деталь: проверьте материалы и станок.");
    bBusy=false;PendingRecipe=NAME_None;UpdateLock();if(Screen)Screen->Refresh();
}
bool AEngineeringDirector::TryInteract()
{
    if(!bInitialized || !bInsideLaboratory || bBusy || ScreenMode)return false;
    FindNearest();if(!Nearest)return false;Feedback.Empty();
    switch(Nearest->Role)
    {
    case EEngineeringRole::Material:
        if(Progress->Collected.Contains(Nearest->ObjectId))return false;
        Progress->Collected.Add(Nearest->ObjectId);Progress->Add(Nearest->Item,1);
        Feedback=TEXT("Найдено: ")+UEngineeringProgress::ItemName(Nearest->Item)+TEXT(".");Progress->Record(Feedback);UpdateVisuals();break;
    case EEngineeringRole::Inspect:
        if(!Progress->bInspected){Progress->bInspected=true;Progress->Record(TEXT("Установка не запускается: сломан привод и оборван силовой кабель. Нужны два новых узла."));Progress->Record(TEXT("Чертёж привода: металлическую заготовку обработать на станке. Шестерню соединить с крепежом на верстаке. Чертёж кабеля: соединить провод с изолятором на верстаке."));}
        Feedback=TEXT("Неисправности и чертежи записаны в журнал: J.");break;
    case EEngineeringRole::Saw:case EEngineeringRole::Workbench:
        if(!Progress->bInspected){Feedback=TEXT("Сначала осмотрите установку, чтобы узнать нужные детали.");break;}
        Station=Nearest;Feedback=Nearest->Role==EEngineeringRole::Saw?TEXT("На станке: 1 металлическая заготовка → 1 шестерня."):TEXT("На верстаке: шестерня + крепёж → привод; провод + изолятор → кабель.");SetMode(1);break;
    case EEngineeringRole::DriveSocket:
        if(Progress->bDriveInstalled){Feedback=TEXT("Привод уже установлен.");break;}
        if(!Progress->Count(EEngineeringItem::Drive)){Feedback=TEXT("Нужен собранный приводной узел.");break;}
        Progress->Add(EEngineeringItem::Drive,-1);Progress->bDriveInstalled=true;Feedback=TEXT("Привод установлен.");Progress->Record(Feedback);UpdateVisuals();break;
    case EEngineeringRole::CableSocket:
        if(Progress->bCableInstalled){Feedback=TEXT("Кабель уже подключён.");break;}
        if(!Progress->Count(EEngineeringItem::Cable)){Feedback=TEXT("Нужен силовой кабель: провод + изолятор.");break;}
        Progress->Add(EEngineeringItem::Cable,-1);Progress->bCableInstalled=true;Feedback=TEXT("Силовой кабель подключён.");Progress->Record(Feedback);UpdateVisuals();break;
    case EEngineeringRole::Start:
        if(Progress->bLabRunning){Feedback=TEXT("Установка уже работает.");break;}
        if(!Progress->bDriveInstalled || !Progress->bCableInstalled){Feedback=TEXT("Запуск невозможен: установите привод и подключите кабель.");break;}
        Progress->bLabRunning=true;Feedback=TEXT("Лабораторная установка запущена. Ремонт завершён.");Progress->Record(Feedback);UpdateVisuals();break;
    }
    if(Screen)Screen->Refresh();return true;
}
void AEngineeringDirector::UpdateVisuals()
{
    if(!Progress)return;
    for(auto* O:Objects)if(IsValid(O) && O->Role==EEngineeringRole::Material)O->SetActorHiddenInGame(Progress->Collected.Contains(O->ObjectId));
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->ActorHasTag(TEXT("LabDriveInstalled")))It->SetActorHiddenInGame(!Progress->bDriveInstalled);
        if(It->ActorHasTag(TEXT("LabCableInstalled")))It->SetActorHiddenInGame(!Progress->bCableInstalled);
        if(It->ActorHasTag(TEXT("LabPowered")))It->SetActorHiddenInGame(!Progress->bLabRunning);
        if(auto* Light=Cast<APointLight>(*It))if(It->ActorHasTag(TEXT("LabPowered")))Light->GetPointLightComponent()->SetVisibility(Progress->bLabRunning);
        if(It->ActorHasTag(TEXT("LabRepairGate"))){It->SetActorHiddenInGame(Progress->bLabRunning);It->SetActorEnableCollision(!Progress->bLabRunning);}
    }
}
void AEngineeringDirector::Tick(float Dt)
{
    Super::Tick(Dt);if(!bInitialized){Initialize();return;}if(!Player || !Player->GetPawn())return;
    if(Player->WasInputKeyJustPressed(EKeys::J))ToggleJournal();
    if(ScreenMode && Player->WasInputKeyJustPressed(EKeys::Tab))CloseScreen();
    if(bInsideLaboratory)
    {
        FindNearest();
        if(Player->WasInputKeyJustPressed(EKeys::E))TryInteract();
        if(bBusy){BusyElapsed+=Dt;if(BusyElapsed>=.9f)FinishRecipe();}
    }
    UiElapsed+=Dt;if(UiElapsed>.1f){UiElapsed=0;if(Screen)Screen->Refresh();}
}
void AEngineeringDirector::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Player && bOwnLock){Player->SetIgnoreMoveInput(false);Player->SetIgnoreLookInput(false);}
    if(Screen)Screen->RemoveFromParent();Super::EndPlay(Reason);
}

AEngineeringPortal::AEngineeringPortal()
{
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickInterval=.08f;
    Trigger=CreateDefaultSubobject<UBoxComponent>(TEXT("DoorTrigger"));SetRootComponent(Trigger);Trigger->SetBoxExtent(FVector(110,130,150));Trigger->SetCollisionProfileName(TEXT("NoCollision"));
}
void AEngineeringPortal::Tick(float Dt)
{
    Super::Tick(Dt);Alive+=Dt;if(Alive<1.f || bTravelling || Destination.IsNull())return;
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC || !PC->GetPawn())return;
    auto* P=PC->GetPawn();const FVector Local=Trigger->GetComponentTransform().InverseTransformPosition(P->GetActorLocation());const FVector Extent=Trigger->GetUnscaledBoxExtent();
    if(FMath::Abs(Local.X)>Extent.X || FMath::Abs(Local.Y)>Extent.Y || FMath::Abs(Local.Z)>Extent.Z)return;
    for(TActorIterator<AEngineeringDirector> It(GetWorld());It;++It)if(It->ScreenMode || It->bBusy)return;
    auto* State=GetGameInstance()->GetSubsystem<UEngineeringProgress>();if(!State)return;
    if(bEnteringLab)
    {
        for(TActorIterator<AStoryEpisodeDirector> It(GetWorld());It;++It)
        {
            if(It->bControlLocked || It->bActionInProgress)return;
            State->bStorySaved=true;State->StoryIndex=It->CurrentStepIndex;State->StoryItem=int32(It->ItemStage);State->StoryQuality=It->SampleQuality;
            State->StoryAttempts=It->MachineAttempts;State->bStoryWorks=It->bMachineWorks;State->StoryObjective=It->Objective;State->StoryCompleted=It->CompletedStepIds;
        }
        State->OutdoorReturn=ReturnPosition;State->OutdoorRotation=P->GetActorRotation();
    }
    else State->bReturnPending=State->OutdoorReturn!=FVector::ZeroVector;
    UWorld* Target=Destination.LoadSynchronous();if(!Target){UE_LOG(LogTemp,Error,TEXT("Engineering portal destination is missing"));return;}
    bTravelling=true;UGameplayStatics::OpenLevelBySoftObjectPtr(this,Destination);
}
