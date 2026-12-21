// Lua scripts inside the running game (test menu, "Scripts" tab). Scripts reach every object through Unreal's reflection:
// properties are read and written, functions called, assets listed. One Lua state lives until Reset, so a script can
// leave functions and tables for the next one. Every call into Lua has a time limit, so an endless loop ends with an error.
#pragma once
#include "CoreMinimal.h"
struct lua_State; class UDGUI;

struct FDGLua
{
	static FDGLua& Get();
	void Init(UDGUI* U);
	/** Runs code (a file's text or what was typed). Typed code that is an expression has its value printed. False on an error. */
	bool Run(const FString& Code, const FString& Name, bool bTyped);
	/** A fresh Lua state: everything earlier scripts left behind is gone. */
	void Reset();
	/** The folder of .lua files (beside the saves) and its files, by name. Writes README.txt and examples when it is empty. */
	FString Folder() const;
	TArray<FString> Files() const;
	bool RunFile(const FString& File);

	/** Output, newest last (at most 300 lines); Rev changes with every new line. */
	TArray<FString> Lines; int32 Rev = 0; void Print(const FString& S);
	FString Text() const { return FString::Join(Lines, TEXT("\n")); }
	/** Seconds one call into Lua may take. */
	float Limit = 5; double Deadline = 0;
	TWeakObjectPtr<UDGUI> UI;
private:
	lua_State* L = nullptr; void Open();
};
