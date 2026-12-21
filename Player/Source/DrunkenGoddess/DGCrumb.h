// Short notes in Android's own log ("Reflux") and in files/reflux_notes.txt (the run before: reflux_notes.last.txt), which also work in the finished app, where Unreal's log is left out. After a crash the next start
// copies them into the report in the Downloads folder (DrunkenGoddess_UPL.xml, refluxReport). On the Mac they go to Unreal's log.
#pragma once
#include "CoreMinimal.h"
void DGCrumb(const FString& Text);
