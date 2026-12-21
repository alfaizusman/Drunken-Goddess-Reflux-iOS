// Game data read from Content/Data: screen layouts, translated text, fonts. Plus setting any property from JSON.
#pragma once
#include "DGPlatform.h"
/** Folder of the films: phones have their own, smaller ones. */
#if DG_PHONE
#define DG_MOVIES TEXT("MoviesPhone")
#else
#define DG_MOVIES TEXT("Movies")
#endif
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Fonts/SlateFontInfo.h"

typedef TSharedPtr<FJsonObject> FJObj;
typedef TSharedPtr<FJsonValue> FJVal;

struct FDGData
{
	/** Layout of one of the original's screens, e.g. "WB_Title". Null if there is none. */
	static FJObj Screen(const FString& Name);
	static FJObj LoadJson(const FString& RelToData);

	/** Translated text. Table is "UI", "Trick", ... (or the full "DA_LocalizeTextData_UI"). */
	static FText Text(const FString& Table, const FString& Key);
	static bool HasText(const FString& Table, const FString& Key);
	static const FString& Language();
	static void SetLanguage(const FString& Code);

	/** The game's fonts (Oswald, Shippori Antique, MiSans ... chosen by language), from the plain font files. */
	static TSharedPtr<const FCompositeFont> Font(const FString& OriginalPath);

	/** Original asset path -> asset in this project (sprites lead to their picture). */
	static UObject* Asset(const FString& OriginalPath, bool bQuiet = false);

	/** Text described in a layout ({table,key}, {src} or {inv}). Returns the table and key when it is a translated one. */
	static FText TextOf(const FJVal& V, FString* Table = nullptr, FString* Key = nullptr);

	/** Set the properties named in Props on an object or struct; names that don't exist are skipped. */
	static void Apply(UStruct* Type, void* Data, const FJObj& Props, const TSet<FString>* Skip = nullptr);
	static void ApplyObj(UObject* Obj, const FJObj& Props, const TSet<FString>* Skip = nullptr) { if (Obj && Props) Apply(Obj->GetClass(), Obj, Props, Skip); }
	static void SetProp(FProperty* P, void* Value, const FJVal& V);
};
