#include "DGPublic.h"
#include "DGPlatform.h"
#include "DGAssets.h"
#include "DGImportHere.h"
#include "Containers/Ticker.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/KismetSystemLibrary.h"

#if PLATFORM_IOS // the iOS port's own page and releases (DGLauncher.h's Repo)
#include "DGLauncher.h"
const TCHAR* FDGPublic::Page = DGLauncher::Repo;
static const TCHAR* Latest = TEXT("https://api.github.com/repos/huzaifahshahid71-ops/Drunken-Goddess-Reflux-iOS/releases/latest");
#else
const TCHAR* FDGPublic::Page = TEXT("https://github.com/Hector6729/reflux-player");
static const TCHAR* Latest = TEXT("https://api.github.com/repos/Hector6729/reflux-player/releases/latest");
#endif

FString FDGPublic::Version()
{
	FString S; TSharedPtr<FJsonObject> J;
	return FFileHelper::LoadFileToString(S, *(FPaths::ProjectContentDir() / TEXT("Ours/public.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), J) && J ? J->GetStringField(TEXT("version")) : FString(TEXT("0.0.0"));
}

static FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
static TSharedRef<SWidget> Button(const FText& T, TFunction<void()> Do)
{
	return SNew(SBox).Padding(8, 0).MinDesiredWidth(220).MinDesiredHeight(64)
		[ SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })
			[ SNew(STextBlock).Text(T).Font(Font(20)) ] ];
}
static FText Why(FDGAssets::EPack P)
{
	switch (P)
	{
	case FDGAssets::EPack::Older: return INVTEXT("Your pack was made by an older version and has to be made again: choose your game once more. Your saves are kept.");
	case FDGAssets::EPack::Newer: return INVTEXT("The pack in that folder is newer than this app. Get the latest Reflux Player from the project page.");
	case FDGAssets::EPack::OtherDevice: return INVTEXT("The pack in that folder was made for another kind of device (Mac or phone). Import again for this one.");
	default: return INVTEXT("No pack found yet.");
	}
}

void FDGPublic::ShowImport(UGameInstance* GI, TFunction<void()> OnReady)
{
	UGameViewportClient* V = GI ? GI->GetGameViewportClient() : nullptr; if (!V) return;
	// the buttons' code is made before the widgets it refers to, so it holds them through these
	TSharedRef<TSharedPtr<SWidget>> Root = MakeShared<TSharedPtr<SWidget>>(); TSharedRef<FText> Status = MakeShared<FText>(Why(FDGAssets::Check(FDGAssets::PackHome()))); TWeakObjectPtr<UGameViewportClient> WV = V;
	TSharedRef<bool> bGone = MakeShared<bool>(false);
	auto TryPack = [WV, Status, OnReady, Root, bGone]
	{
		FDGAssets::Refresh();
		if (!FDGAssets::On()) { *Status = Why(FDGAssets::Check(FDGAssets::PackHome())); return false; }
		if (WV.IsValid() && Root->IsValid()) WV->RemoveViewportWidgetContent(Root->ToSharedRef());
		*bGone = true; OnReady(); return true;
	};
	const bool bHere = FDGImportHere::Available(); // the pack can be made in this app (the public Android and Mac apps)
	FString Text = TEXT("Reflux Player is an unofficial fan project, not made or endorsed by the makers of Drunken Goddess Reflux. It contains nothing from the game: it plays your own copy.\n"
		"The game's assets are copyrighted by their owners. The pack made from your copy is for your own use only: don't share it.\n\n");
	if (bHere)
	{
#if PLATFORM_ANDROID
		Text += TEXT(
			"Make its data pack here, from your copy of the game:\n"
			"1.  Copy the game to this phone: the game's folder, or the zip you downloaded.\n"
			"2.  Press Choose game folder or Choose game zip, and pick it.\n"
			"3.  Wait a few minutes while the pack is made. Afterwards you can delete the game's files from the phone.\n\n"
			"Or make the pack on a computer with Reflux Importer and copy it over USB (see the project page).");
#elif PLATFORM_IOS
		Text += TEXT(
			"Make its data pack here, from your copy of the game:\n"
			"1.  Copy the game to this device (in the Files app, On My iPhone or On My iPad): the game's folder, or its zip.\n"
			"2.  Press Choose game and pick that folder or zip.\n"
			"3.  Keep this app open for a few minutes while the pack is made. Afterwards you can delete the game's files.\n\n"
			"Or make the pack on a Mac with Reflux Importer --ios and copy it in with Finder (see the project page).");
#else
		Text += TEXT(
			"Make its data pack here, from your copy of the game:\n"
			"1.  Press Choose game and pick the folder your game is installed in (or the game's zip).\n"
			"2.  Wait a minute or two while the pack is made. Your game's files are only read, never changed.\n\n"
			"Or make the pack with Reflux Importer from the project page, then press Check again. It saves the pack in\n     ")
			+ FDGAssets::PackHome().Replace(*FPlatformMisc::GetEnvironmentVariable(TEXT("HOME")), TEXT("~"));
#endif
	}
	else
	{
#if PLATFORM_ANDROID
		const FString Where = TEXT("3.  Connect this phone by USB and let the importer copy the pack onto it.\n");
#elif PLATFORM_IOS
		const FString Where = TEXT("3.  Make it with --ios (or --small, for older iPhones and iPads), connect this device to the Mac, open it in Finder,\n     and drag the folder Pack onto Reflux iOS in its Files tab.\n");
#else
		const FString Where = TEXT("3.  It saves the pack where this app finds it:\n     ") + FDGAssets::PackHome().Replace(*FPlatformMisc::GetEnvironmentVariable(TEXT("HOME")), TEXT("~")) + TEXT("\n");
#endif
		Text += TEXT("1.  Get Reflux Importer from the project page (Mac or Windows).\n2.  Run it and choose the folder where your copy of the game is installed.\n") + Where + TEXT("4.  Come back here and press Check again.");
	}
	using EI = FDGImportHere::EState;
	auto Busy = [] { const EI S = FDGImportHere::State(); return S == EI::Choosing || S == EI::Unzipping || S == EI::Making; };
	auto Shown = [Busy] { return Busy() ? EVisibility::Collapsed : EVisibility::Visible; };
	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox).Visibility_Lambda(Shown);
	if (bHere)
	{
#if PLATFORM_ANDROID
		Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Choose game folder"), [] { FDGImportHere::Choose(false); }) ];
		Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Choose game zip"), [] { FDGImportHere::Choose(true); }) ];
#else
		Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Choose game"), [] { FDGImportHere::Choose(false); }) ];
#endif
	}
	Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Check again"), [TryPack] { TryPack(); }) ];
	Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Project page"), [] { FPlatformProcess::LaunchURL(Page, nullptr, nullptr); }) ];
	Buttons->AddSlot().AutoWidth()[ Button(INVTEXT("Quit"), [] { FPlatformMisc::RequestExit(false); }) ];
	const int32 Size = bHere && PLATFORM_ANDROID ? 17 : 20;
	TSharedRef<SWidget> W = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.015f, 0.03f)).Padding(bHere ? 40 : 60)
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[ SNew(STextBlock).Text(INVTEXT("Reflux Player")).Font(Font(bHere ? 36 : 44, true)).ColorAndOpacity(FLinearColor(0.95f, 0.75f, 0.35f)) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[ SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(Size)).AutoWrapText(true) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
			[
				SNew(STextBlock).Font(Font(Size, true)).AutoWrapText(true)
					.Text_Lambda([Status] { const FDGImportHere::EState S = FDGImportHere::State(); return S == FDGImportHere::EState::Idle || S == FDGImportHere::EState::Done ? *Status : FDGImportHere::Status(); })
					.ColorAndOpacity_Lambda([Busy] { return FSlateColor(Busy() ? FLinearColor(0.85f, 0.85f, 0.9f) : FLinearColor(1.f, 0.5f, 0.45f)); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)
			[
				SNew(SBox).HeightOverride(18).Visibility_Lambda([] { return FDGImportHere::Fraction() >= 0.f ? EVisibility::Visible : EVisibility::Collapsed; })
				[ SNew(SProgressBar).Percent_Lambda([] { return TOptional<float>(FMath::Max(0.f, FDGImportHere::Fraction())); }).FillColorAndOpacity(FLinearColor(0.95f, 0.75f, 0.35f)) ]
			]
			+ SVerticalBox::Slot().AutoHeight()[ Buttons ]
		]
	];
	*Root = W; V->AddViewportWidgetContent(W, 1000);
	// the phone import advances every frame; once its pack is made, the game starts as after Check again
	if (bHere) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([TryPack, bGone, Status](float)
	{
		if (*bGone) return false;
		static FDGImportHere::EState Was = FDGImportHere::EState::Idle; FDGImportHere::Tick();
		const FDGImportHere::EState S = FDGImportHere::State();
		if (S == FDGImportHere::EState::Done && Was != S && !TryPack()) *Status = FText::FromString(TEXT("The pack was made, but the app can't use it: ") + Why(FDGAssets::Check(FDGAssets::PackHome())).ToString());
		Was = S;
		return !*bGone;
	}));
}

static TArray<int32> Parts(FString V) { V.RemoveFromStart(TEXT("v")); TArray<FString> L; V.ParseIntoArray(L, TEXT(".")); TArray<int32> R; for (const FString& X : L) R.Add(FCString::Atoi(*X)); while (R.Num() < 3) R.Add(0); return R; }
static bool Newer(const FString& A, const FString& B) { const TArray<int32> X = Parts(A), Y = Parts(B); for (int32 I = 0; I < 3; ++I) if (X[I] != Y[I]) return X[I] > Y[I]; return false; }

void FDGPublic::CheckUpdate(UGameInstance* GI)
{
	static bool bAsked = false; if (bAsked || FParse::Param(FCommandLine::Get(), TEXT("DGNoUpdateCheck"))) return; bAsked = true;
	TWeakObjectPtr<UGameInstance> WGI = GI;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(Latest); R->SetVerb(TEXT("GET"));
	R->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json")); R->SetHeader(TEXT("User-Agent"), TEXT("RefluxPlayer"));
	R->OnProcessRequestComplete().BindLambda([WGI](FHttpRequestPtr, FHttpResponsePtr Res, bool bOk)
	{
		TSharedPtr<FJsonObject> J; if (!bOk || !Res || Res->GetResponseCode() != 200 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Res->GetContentAsString()), J) || !J) return;
		const FString Tag = J->GetStringField(TEXT("tag_name")), Url = J->GetStringField(TEXT("html_url"));
		UE_LOG(LogTemp, Display, TEXT("DG: latest release %s, this app %s"), *Tag, *Version());
		if (!Newer(Tag, Version()) || !WGI.IsValid() || !WGI->GetGameViewportClient()) return;
		TSharedRef<TWeakPtr<SWidget>> Me = MakeShared<TWeakPtr<SWidget>>(); TWeakObjectPtr<UGameViewportClient> WV = WGI->GetGameViewportClient();
		TSharedRef<SWidget> W = SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.75f)).Padding(16)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
				[ SNew(STextBlock).Font(Font(18)).Text(FText::FromString(FString::Printf(TEXT("Reflux Player %s is out (you have %s)."), *Tag, *Version()))) ]
				+ SHorizontalBox::Slot().AutoWidth()[ SNew(SButton).OnClicked_Lambda([Url] { FPlatformProcess::LaunchURL(*Url, nullptr, nullptr); return FReply::Handled(); })[ SNew(STextBlock).Font(Font(18)).Text(INVTEXT("Get it")) ] ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[ SNew(SButton).OnClicked_Lambda([WV, Me] { if (WV.IsValid() && Me->IsValid()) WV->RemoveViewportWidgetContent(Me->Pin().ToSharedRef()); return FReply::Handled(); })[ SNew(STextBlock).Font(Font(18)).Text(INVTEXT("Close")) ] ]
			]
		];
		*Me = W; WGI->GetGameViewportClient()->AddViewportWidgetContent(W, 1001);
	});
	R->ProcessRequest();
}
