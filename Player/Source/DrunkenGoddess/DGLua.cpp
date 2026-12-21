#include "DGLua.h"
#include "DGPlatform.h"
#include "DGUI.h"
#include "DGDirector.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "Misc/StringOutputDevice.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "Lua/lua.hpp"
#if PLATFORM_ANDROID
#include <sys/stat.h>
#endif

FDGLua& FDGLua::Get() { static FDGLua S; return S; }
void FDGLua::Init(UDGUI* U) { UI = U; }
void FDGLua::Print(const FString& S)
{
	TArray<FString> P; S.ParseIntoArray(P, TEXT("\n"), false); if (!P.Num()) P.Add(FString());
	for (FString& X : P) { Lines.Add(MoveTemp(X)); } if (Lines.Num() > 300) Lines.RemoveAt(0, Lines.Num() - 300); ++Rev;
	UE_LOG(LogTemp, Display, TEXT("DG lua: %s"), *S);
}

namespace
{
	FString Str(lua_State* L, int I) { size_t N = 0; const char* S = luaL_tolstring(L, I, &N); FString R = FString(FUTF8ToTCHAR(S, N)); lua_pop(L, 1); return R; }
	void PushStr(lua_State* L, const FString& S) { FTCHARToUTF8 U(*S); lua_pushlstring(L, U.Get(), U.Length()); }
	FString Arg(lua_State* L, int I) { size_t N = 0; const char* S = luaL_checklstring(L, I, &N); return FString(FUTF8ToTCHAR(S, N)); }

	// ---------------------------------------------------------------- objects
	const char* ObjMeta = "ue.object";
	struct FBox { FWeakObjectPtr W; };
	void PushObj(lua_State* L, UObject* O)
	{
		if (!O) { lua_pushnil(L); return; }
		FBox* B = (FBox*)lua_newuserdatauv(L, sizeof(FBox), 0); new (B) FBox(); B->W = O; luaL_setmetatable(L, ObjMeta);
	}
	UObject* ToObj(lua_State* L, int I) { FBox* B = (FBox*)luaL_testudata(L, I, ObjMeta); return B ? B->W.Get() : nullptr; }
	UObject* CheckObj(lua_State* L, int I) { FBox* B = (FBox*)luaL_checkudata(L, I, ObjMeta); UObject* O = B->W.Get(); if (!O) luaL_error(L, "the object is gone"); return O; }

	// ---------------------------------------------------------------- values of properties
	void Push(lua_State* L, FProperty* P, const void* V, int Depth);
	void PushStruct(lua_State* L, UStruct* S, const void* V, int Depth)
	{
		lua_newtable(L); for (TFieldIterator<FProperty> It(S); It; ++It) { PushStr(L, It->GetName()); Push(L, *It, It->ContainerPtrToValuePtr<void>(V), Depth + 1); lua_settable(L, -3); }
	}
	void Push(lua_State* L, FProperty* P, const void* V, int Depth)
	{
		if (Depth > 6) { FString T; P->ExportTextItem_Direct(T, V, nullptr, nullptr, PPF_None); PushStr(L, T); return; }
		if (FBoolProperty* B = CastField<FBoolProperty>(P)) { lua_pushboolean(L, B->GetPropertyValue(V)); return; }
		if (FEnumProperty* E = CastField<FEnumProperty>(P)) { const int64 X = E->GetUnderlyingProperty()->GetSignedIntPropertyValue(V); PushStr(L, E->GetEnum()->GetNameStringByValue(X)); return; }
		if (FByteProperty* By = CastField<FByteProperty>(P); By && By->Enum) { PushStr(L, By->Enum->GetNameStringByValue(By->GetPropertyValue(V))); return; }
		if (FNumericProperty* N = CastField<FNumericProperty>(P)) { if (N->IsFloatingPoint()) lua_pushnumber(L, N->GetFloatingPointPropertyValue(V)); else lua_pushinteger(L, (lua_Integer)N->GetSignedIntPropertyValue(V)); return; }
		if (FStrProperty* S = CastField<FStrProperty>(P)) { PushStr(L, S->GetPropertyValue(V)); return; }
		if (FNameProperty* Nm = CastField<FNameProperty>(P)) { PushStr(L, Nm->GetPropertyValue(V).ToString()); return; }
		if (FTextProperty* T = CastField<FTextProperty>(P)) { PushStr(L, T->GetPropertyValue(V).ToString()); return; }
		if (FObjectPropertyBase* O = CastField<FObjectPropertyBase>(P)) { PushObj(L, O->GetObjectPropertyValue(V)); return; }
		if (FStructProperty* St = CastField<FStructProperty>(P)) { PushStruct(L, St->Struct, V, Depth); return; }
		if (FArrayProperty* A = CastField<FArrayProperty>(P))
		{
			FScriptArrayHelper H(A, V); lua_createtable(L, FMath::Min(H.Num(), 2000), 0);
			for (int32 I = 0; I < H.Num() && I < 2000; ++I) { Push(L, A->Inner, H.GetRawPtr(I), Depth + 1); lua_rawseti(L, -2, I + 1); } return;
		}
		if (FSetProperty* Se = CastField<FSetProperty>(P))
		{
			FScriptSetHelper H(Se, V); lua_newtable(L); int K = 1; for (int32 I = 0; I < H.GetMaxIndex() && K <= 2000; ++I) if (H.IsValidIndex(I)) { Push(L, Se->ElementProp, H.GetElementPtr(I), Depth + 1); lua_rawseti(L, -2, K++); } return;
		}
		if (FMapProperty* M = CastField<FMapProperty>(P))
		{
			FScriptMapHelper H(M, V); lua_newtable(L); int K = 0;
			for (int32 I = 0; I < H.GetMaxIndex() && K < 2000; ++I) if (H.IsValidIndex(I)) { ++K; Push(L, M->KeyProp, H.GetKeyPtr(I), Depth + 1); if (lua_isnil(L, -1)) { lua_pop(L, 1); continue; } Push(L, M->ValueProp, H.GetValuePtr(I), Depth + 1); lua_settable(L, -3); } return;
		}
		FString T; P->ExportTextItem_Direct(T, V, nullptr, nullptr, PPF_None); PushStr(L, T);
	}
	/** Lua value at I into the property's value at V; text that Unreal understands (as in its .ini files) works for anything. */
	void Set(lua_State* L, FProperty* P, void* V, int I, UObject* Owner)
	{
		I = lua_absindex(L, I);
		if (FBoolProperty* B = CastField<FBoolProperty>(P)) { B->SetPropertyValue(V, lua_toboolean(L, I) != 0); return; }
		if (FObjectPropertyBase* O = CastField<FObjectPropertyBase>(P); O && (lua_isnil(L, I) || lua_isuserdata(L, I)))
		{
			UObject* X = lua_isnil(L, I) ? nullptr : CheckObj(L, I); if (X && !X->IsA(O->PropertyClass)) luaL_error(L, "%s needs a %s", TCHAR_TO_UTF8(*P->GetName()), TCHAR_TO_UTF8(*O->PropertyClass->GetName()));
			O->SetObjectPropertyValue(V, X); return;
		}
		if (FNumericProperty* N = CastField<FNumericProperty>(P); N && lua_type(L, I) == LUA_TNUMBER && !(CastField<FByteProperty>(P) && CastField<FByteProperty>(P)->Enum))
		{ if (N->IsFloatingPoint()) N->SetFloatingPointPropertyValue(V, lua_tonumber(L, I)); else N->SetIntPropertyValue(V, (int64)lua_tointeger(L, I)); return; }
		if (FStructProperty* St = CastField<FStructProperty>(P); St && lua_istable(L, I))
		{
			lua_pushnil(L); while (lua_next(L, I)) { if (lua_type(L, -2) == LUA_TSTRING) { if (FProperty* F = St->Struct->FindPropertyByName(FName(*Str(L, -2)))) Set(L, F, F->ContainerPtrToValuePtr<void>(V), -1, Owner); } lua_pop(L, 1); } return;
		}
		if (FArrayProperty* A = CastField<FArrayProperty>(P); A && lua_istable(L, I))
		{
			FScriptArrayHelper H(A, V); const int32 Num = (int32)lua_rawlen(L, I); H.Resize(Num); for (int32 K = 0; K < Num; ++K) { lua_rawgeti(L, I, K + 1); Set(L, A->Inner, H.GetRawPtr(K), -1, Owner); lua_pop(L, 1); } return;
		}
		const FString T = Str(L, I);
		if (FStrProperty* S = CastField<FStrProperty>(P)) { S->SetPropertyValue(V, T); return; }
		if (FNameProperty* Nm = CastField<FNameProperty>(P)) { Nm->SetPropertyValue(V, FName(*T)); return; }
		if (FTextProperty* Tx = CastField<FTextProperty>(P)) { Tx->SetPropertyValue(V, FText::FromString(T)); return; }
		if (!P->ImportText_Direct(*T, V, Owner, PPF_None)) luaL_error(L, "%s does not take \"%s\"", TCHAR_TO_UTF8(*P->GetName()), TCHAR_TO_UTF8(*T));
	}
	FString TypeName(FProperty* P) { return P->GetCPPType(); }

	// ---------------------------------------------------------------- calling functions
	int Call(lua_State* L, UObject* O, UFunction* F, int First)
	{
		uint8* Buf = (uint8*)FMemory::Malloc(FMath::Max((int32)F->ParmsSize, 1), 16); FMemory::Memzero(Buf, FMath::Max((int32)F->ParmsSize, 1));
		for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) It->InitializeValue_InContainer(Buf);
		int A = First; const int Top = lua_gettop(L);
		for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_ReturnParm) || (It->HasAnyPropertyFlags(CPF_OutParm) && !It->HasAnyPropertyFlags(CPF_ReferenceParm | CPF_ConstParm))) continue;
			if (A <= Top) Set(L, *It, It->ContainerPtrToValuePtr<void>(Buf), A, O); ++A;
		}
		O->ProcessEvent(F, Buf);
		int R = 0;
		for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) if (It->HasAnyPropertyFlags(CPF_ReturnParm)) { Push(L, *It, It->ContainerPtrToValuePtr<void>(Buf), 0); ++R; }
		for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) if (It->HasAnyPropertyFlags(CPF_OutParm) && !It->HasAnyPropertyFlags(CPF_ReturnParm | CPF_ConstParm)) { Push(L, *It, It->ContainerPtrToValuePtr<void>(Buf), 0); ++R; }
		for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) It->DestroyValue_InContainer(Buf);
		FMemory::Free(Buf); return R;
	}

	// ---------------------------------------------------------------- methods of an object (o:name() ...)
	int MName(lua_State* L) { PushStr(L, CheckObj(L, 1)->GetName()); return 1; }
	int MPath(lua_State* L) { PushStr(L, CheckObj(L, 1)->GetPathName()); return 1; }
	int MClass(lua_State* L) { PushObj(L, CheckObj(L, 1)->GetClass()); return 1; }
	int MOuter(lua_State* L) { PushObj(L, CheckObj(L, 1)->GetOuter()); return 1; }
	int MValid(lua_State* L) { lua_pushboolean(L, ToObj(L, 1) != nullptr); return 1; }
	UClass* FindClass(const FString& N) { if (N.Contains(TEXT("/"))) return FindObject<UClass>(nullptr, *N); return FindFirstObject<UClass>(*N, EFindFirstObjectOptions::NativeFirst); }
	int MIsA(lua_State* L) { UObject* O = CheckObj(L, 1); UClass* C = FindClass(Arg(L, 2)); lua_pushboolean(L, C && O->IsA(C)); return 1; }
	/** o:props() -> { {name=, type=, value=, owner=}, ... } in the order the class declares them, its parents' last */
	int MProps(lua_State* L)
	{
		UObject* O = CheckObj(L, 1); UStruct* S = O->GetClass(); lua_newtable(L); int K = 1;
		for (TFieldIterator<FProperty> It(S); It; ++It)
		{
			lua_createtable(L, 0, 4); PushStr(L, It->GetName()); lua_setfield(L, -2, "name"); PushStr(L, TypeName(*It)); lua_setfield(L, -2, "type"); PushStr(L, It->GetOwnerStruct() ? It->GetOwnerStruct()->GetName() : FString()); lua_setfield(L, -2, "owner");
			FString T; It->ExportTextItem_InContainer(T, O, nullptr, O, PPF_None); if (T.Len() > 500) T = T.Left(500) + TEXT("..."); PushStr(L, T); lua_setfield(L, -2, "value");
			lua_rawseti(L, -2, K++);
		}
		return 1;
	}
	int MFunctions(lua_State* L)
	{
		UObject* O = CheckObj(L, 1); lua_newtable(L); int K = 1;
		for (TFieldIterator<UFunction> It(O->GetClass()); It; ++It) { PushStr(L, It->GetName()); lua_rawseti(L, -2, K++); } return 1;
	}
	int MChildren(lua_State* L)
	{
		UObject* O = CheckObj(L, 1); TArray<UObject*> C; GetObjectsWithOuter(O, C, EGetObjectsFlags::None); lua_createtable(L, C.Num(), 0); int K = 1;
		for (UObject* X : C) { PushObj(L, X); lua_rawseti(L, -2, K++); } return 1;
	}
	int MGet(lua_State* L) { UObject* O = CheckObj(L, 1); FProperty* P = O->GetClass()->FindPropertyByName(FName(*Arg(L, 2))); if (!P) return luaL_error(L, "%s has no property %s", TCHAR_TO_UTF8(*O->GetClass()->GetName()), luaL_checkstring(L, 2)); Push(L, P, P->ContainerPtrToValuePtr<void>(O), 0); return 1; }
	int MSet(lua_State* L) { UObject* O = CheckObj(L, 1); FProperty* P = O->GetClass()->FindPropertyByName(FName(*Arg(L, 2))); if (!P) return luaL_error(L, "%s has no property %s", TCHAR_TO_UTF8(*O->GetClass()->GetName()), luaL_checkstring(L, 2)); luaL_checkany(L, 3); Set(L, P, P->ContainerPtrToValuePtr<void>(O), 3, O); return 0; }
	int MCall(lua_State* L)
	{
		UObject* O = CheckObj(L, 1); const FString N = Arg(L, 2); UFunction* F = O->FindFunction(FName(*N));
		if (!F) return luaL_error(L, "%s has no function %s", TCHAR_TO_UTF8(*O->GetClass()->GetName()), TCHAR_TO_UTF8(*N)); return Call(L, O, F, 3);
	}
	const luaL_Reg Methods[] = { {"name", MName}, {"path", MPath}, {"class", MClass}, {"outer", MOuter}, {"valid", MValid}, {"isa", MIsA}, {"props", MProps}, {"functions", MFunctions}, {"children", MChildren}, {"get", MGet}, {"set", MSet}, {"call", MCall}, {nullptr, nullptr} };

	int OIndex(lua_State* L)
	{
		// methods first, then properties, then functions (o.Jump(o) or o:Jump())
		luaL_getmetatable(L, ObjMeta); lua_getfield(L, -1, "methods"); lua_pushvalue(L, 2); lua_rawget(L, -2); if (!lua_isnil(L, -1)) return 1; lua_pop(L, 3);
		UObject* O = ToObj(L, 1); if (!O || lua_type(L, 2) != LUA_TSTRING) { lua_pushnil(L); return 1; }
		const FName N(*Str(L, 2));
		if (FProperty* P = O->GetClass()->FindPropertyByName(N)) { Push(L, P, P->ContainerPtrToValuePtr<void>(O), 0); return 1; }
		if (O->FindFunction(N)) { lua_pushvalue(L, 2); lua_pushcclosure(L, [](lua_State* L2) -> int { UObject* X = CheckObj(L2, 1); UFunction* F = X->FindFunction(FName(*Str(L2, lua_upvalueindex(1)))); return F ? Call(L2, X, F, 2) : 0; }, 1); return 1; }
		lua_pushnil(L); return 1;
	}
	int ONewIndex(lua_State* L)
	{
		UObject* O = CheckObj(L, 1); FProperty* P = O->GetClass()->FindPropertyByName(FName(*Str(L, 2)));
		if (!P) return luaL_error(L, "%s has no property %s", TCHAR_TO_UTF8(*O->GetClass()->GetName()), luaL_tolstring(L, 2, nullptr));
		Set(L, P, P->ContainerPtrToValuePtr<void>(O), 3, O); return 0;
	}
	int OToString(lua_State* L) { UObject* O = ToObj(L, 1); PushStr(L, O ? FString::Printf(TEXT("%s'%s'"), *O->GetClass()->GetName(), *O->GetPathName()) : FString(TEXT("(gone)"))); return 1; }
	int OEq(lua_State* L) { lua_pushboolean(L, ToObj(L, 1) == ToObj(L, 2)); return 1; }

	// ---------------------------------------------------------------- ue.*
	UWorld* World() { UDGUI* U = FDGLua::Get().UI.Get(); return U ? U->GetWorld() : nullptr; }
	int UFind(lua_State* L) { PushObj(L, StaticFindObject(UObject::StaticClass(), nullptr, *Arg(L, 1))); return 1; }
	int ULoad(lua_State* L) { PushObj(L, LoadObject<UObject>(nullptr, *Arg(L, 1))); return 1; }
	int UClassOf(lua_State* L) { PushObj(L, FindClass(Arg(L, 1))); return 1; }
	/** ue.objects(class, max = 500): live objects of a class (default objects left out) */
	int UObjects(lua_State* L)
	{
		UClass* C = FindClass(Arg(L, 1)); if (!C) return luaL_error(L, "no class %s", luaL_checkstring(L, 1)); const int Max = (int)luaL_optinteger(L, 2, 500);
		lua_newtable(L); int K = 1; for (TObjectIterator<UObject> It; It && K <= Max; ++It) if (It->IsA(C) && !It->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) { PushObj(L, *It); lua_rawseti(L, -2, K++); } return 1;
	}
	int UExec(lua_State* L) { FStringOutputDevice Out; Out.SetAutoEmitLineTerminator(true); const bool b = GEngine && GEngine->Exec(World(), *Arg(L, 1), Out); lua_pushboolean(L, b); PushStr(L, Out); return 2; }
	/** ue.assets(folder, recursive) -> { {name=, class=, path=}, ... } from the asset registry, e.g. ue.assets("/Game/DG") */
	int UAssets(lua_State* L)
	{
		TArray<FAssetData> A; IAssetRegistry::GetChecked().GetAssetsByPath(FName(*Arg(L, 1)), A, lua_toboolean(L, 2) != 0); lua_createtable(L, A.Num(), 0); int K = 1;
		for (const FAssetData& D : A) { lua_createtable(L, 0, 3); PushStr(L, D.AssetName.ToString()); lua_setfield(L, -2, "name"); PushStr(L, D.AssetClassPath.GetAssetName().ToString()); lua_setfield(L, -2, "class"); PushStr(L, D.GetObjectPathString()); lua_setfield(L, -2, "path"); lua_rawseti(L, -2, K++); }
		return 1;
	}
	int UFolders(lua_State* L) { TArray<FString> P; IAssetRegistry::GetChecked().GetSubPaths(Arg(L, 1), P, false); P.Sort(); lua_createtable(L, P.Num(), 0); int K = 1; for (const FString& S : P) { PushStr(L, S); lua_rawseti(L, -2, K++); } return 1; }
	int UWorldF(lua_State* L) { PushObj(L, World()); return 1; }
	int UPlayer(lua_State* L) { UWorld* W = World(); PushObj(L, W ? W->GetFirstPlayerController() : nullptr); return 1; }
	int UGame(lua_State* L) { PushObj(L, FDGLua::Get().UI.Get()); return 1; }
	int UDirector(lua_State* L) { UDGUI* U = FDGLua::Get().UI.Get(); PushObj(L, U ? U->Director() : nullptr); return 1; }
	int UIsObj(lua_State* L) { lua_pushboolean(L, luaL_testudata(L, 1, ObjMeta) != nullptr); return 1; }
	const luaL_Reg UeLib[] = { {"find", UFind}, {"load", ULoad}, {"class", UClassOf}, {"objects", UObjects}, {"exec", UExec}, {"assets", UAssets}, {"folders", UFolders}, {"world", UWorldF}, {"player", UPlayer}, {"game", UGame}, {"director", UDirector}, {"isobject", UIsObj}, {nullptr, nullptr} };

	int LPrint(lua_State* L) { FString S; for (int I = 1; I <= lua_gettop(L); ++I) { if (I > 1) S += TEXT("   "); S += Str(L, I); } FDGLua::Get().Print(S); return 0; }
	void Hook(lua_State* L, lua_Debug*) { if (FPlatformTime::Seconds() > FDGLua::Get().Deadline) luaL_error(L, "stopped: it took longer than %d seconds", (int)FDGLua::Get().Limit); }
	int Trace(lua_State* L) { luaL_traceback(L, L, lua_tostring(L, 1) ? lua_tostring(L, 1) : "error", 1); return 1; }
}

void FDGLua::Open()
{
	if (L) return; L = luaL_newstate();
	// no files, no programs, no C modules: only the language, and the game through "ue"
	static const luaL_Reg Libs[] = { {LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}, {LUA_OSLIBNAME, luaopen_os} };
	for (const luaL_Reg& R : Libs) { luaL_requiref(L, R.name, R.func, 1); lua_pop(L, 1); }
	lua_getglobal(L, "os"); for (const char* K : { "execute", "exit", "remove", "rename", "tmpname", "getenv", "setlocale" }) { lua_pushnil(L); lua_setfield(L, -2, K); } lua_pop(L, 1);
	for (const char* K : { "dofile", "loadfile" }) { lua_pushnil(L); lua_setglobal(L, K); }
	lua_pushcfunction(L, LPrint); lua_setglobal(L, "print");
	luaL_newmetatable(L, ObjMeta); lua_newtable(L); luaL_setfuncs(L, Methods, 0); lua_setfield(L, -2, "methods");
	lua_pushcfunction(L, OIndex); lua_setfield(L, -2, "__index"); lua_pushcfunction(L, ONewIndex); lua_setfield(L, -2, "__newindex"); lua_pushcfunction(L, OToString); lua_setfield(L, -2, "__tostring"); lua_pushcfunction(L, OEq); lua_setfield(L, -2, "__eq"); lua_pop(L, 1);
	luaL_newlib(L, UeLib); lua_setglobal(L, "ue");
	lua_sethook(L, Hook, LUA_MASKCOUNT, 20000);
}
void FDGLua::Reset() { if (L) lua_close(L); L = nullptr; Print(TEXT("-- Lua was started again: nothing of earlier scripts is left")); }

bool FDGLua::Run(const FString& Code, const FString& Name, bool bTyped)
{
	Open(); const int Base = lua_gettop(L);
	lua_pushcfunction(L, Trace);
	FTCHARToUTF8 U(*Code); const FString ChunkName = (bTyped ? TEXT("=") : TEXT("@")) + Name; FTCHARToUTF8 CN(*ChunkName);
	int Err = LUA_ERRSYNTAX;
	if (bTyped) { const FString R = TEXT("return ") + Code; FTCHARToUTF8 RU(*R); Err = luaL_loadbuffer(L, RU.Get(), RU.Length(), CN.Get()); if (Err) lua_pop(L, 1); } // an expression: its value is printed
	if (Err) Err = luaL_loadbuffer(L, U.Get(), U.Length(), CN.Get());
	if (!Err) { Deadline = FPlatformTime::Seconds() + Limit; Err = lua_pcall(L, 0, LUA_MULTRET, Base + 1); }
	if (Err) { Print(TEXT("ERROR: ") + Str(L, -1)); lua_settop(L, Base); return false; }
	const int N = lua_gettop(L) - Base - 1; if (N > 0) { FString S; for (int I = 1; I <= N; ++I) { if (I > 1) S += TEXT("   "); S += Str(L, Base + 1 + I); } Print(S); }
	lua_settop(L, Base); return true;
}

FString FDGLua::Folder() const
{
#if PLATFORM_ANDROID
	return FPaths::ProjectPersistentDownloadDir() / TEXT("Scripts"); // beside "Pack", reachable over USB; the Saved folder is private to the app
#elif PLATFORM_IOS
	return FPlatformMisc::GetEnvironmentVariable(TEXT("HOME")) / TEXT("Documents/Scripts"); // beside "Pack", reachable with Finder and the Files app
#else
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Scripts"));
#endif
}
TArray<FString> FDGLua::Files() const
{
	const FString D = Folder(); IFileManager& F = IFileManager::Get();
#if PLATFORM_ANDROID
	// adb push writes as the folder's group, so the folder needs group write and the set-group flag of "files" above it. It gets both only while it is made:
	// chmod by the app takes the flag away again (Android 13 and 14).
	// The engine's MakeDirectory leaves group write out, so a plain mkdir makes the last folder.
	F.MakeDirectory(*FPaths::GetPath(D), true); const mode_t Mask = umask(0007); mkdir(TCHAR_TO_UTF8(*D), 0770); umask(Mask);
#else
	F.MakeDirectory(*D, true);
#endif
	TArray<FString> N; F.FindFiles(N, *(D / TEXT("*.lua")), true, false);
	if (!N.Num() && !F.FileExists(*(D / TEXT("README.txt"))))
	{
		FFileHelper::SaveStringToFile(TEXT("Lua scripts for the test menu's Scripts tab. Put .lua files here (Lua 5.4).\n\n")
			TEXT("print(...)                 writes to the output\n")
			TEXT("ue.find(path)              an object by its path, ue.load(path) loads an asset\n")
			TEXT("ue.objects(class, max)     live objects of a class, e.g. ue.objects(\"StaticMeshActor\", 20)\n")
			TEXT("ue.class(name)             a class; ue.world(), ue.player(), ue.game(), ue.director()\n")
			TEXT("ue.assets(folder, sub)     assets in a folder, ue.folders(folder) its sub-folders\n")
			TEXT("ue.exec(command)           a console command; returns ok, output\n\n")
			TEXT("o.Property, o.Property = v read and write a property (numbers, text, tables for structs and arrays)\n")
			TEXT("o:Function(...)            call a function; o:call(\"Name\", ...) does the same\n")
			TEXT("o:name() o:path() o:class() o:outer() o:children() o:props() o:functions() o:isa(class) o:valid()\n\n")
			TEXT("A script may run 5 seconds at most. Scripts can change anything in the running game and your saves:\n")
			TEXT("only run scripts you trust.\n"), *(D / TEXT("README.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FFileHelper::SaveStringToFile(TEXT("-- where am I, and what is around\nlocal p = ue.player()\nprint(\"player:\", p)\nlocal pawn = p and p:K2_GetPawn()\nif pawn then print(\"at\", pawn:K2_GetActorLocation().X, pawn:K2_GetActorLocation().Y) end\nfor i, a in ipairs(ue.objects(\"Actor\", 15)) do print(i, a:name(), a:class():name()) end\n"),
			*(D / TEXT("hello.lua")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FFileHelper::SaveStringToFile(TEXT("-- the properties of the game's director (the part that runs scenes, matches and walking)\nlocal d = ue.director()\nfor _, p in ipairs(d:props()) do\n  if p.owner == d:class():name() then print(p.name, \"=\", p.value) end\nend\n"),
			*(D / TEXT("director.lua")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		F.FindFiles(N, *(D / TEXT("*.lua")), true, false);
	}
	N.Sort(); return N;
}
bool FDGLua::RunFile(const FString& File)
{
	FString C; if (!FFileHelper::LoadFileToString(C, *(Folder() / File))) { Print(TEXT("ERROR: cannot read ") + File); return false; }
	Print(TEXT("> ") + File); return Run(C, File, false);
}
