// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Models/HorizonSteam.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

bool FHorizonSteamRules::IsTicketHex(const FString& Value)
{
    if (Value.IsEmpty() || Value.Len()>4096) return false;
    for (TCHAR C:Value) if (!(C>='0' && C<='9') && !(C>='a' && C<='f') && !(C>='A' && C<='F')) return false;
    return true;
}
bool FHorizonSteamRules::IsSteamId(const FString& Value)
{
    if (Value.Len()!=17) return false;
    for (TCHAR C:Value) if (C<'0' || C>'9') return false;
    return true;
}
bool FHorizonSteamRules::IsSteamApiName(const FString& Value)
{
    if (Value.IsEmpty() || Value.Len()>128) return false;
    for (TCHAR C:Value) if (!(C>='a' && C<='z') && !(C>='A' && C<='Z') && !(C>='0' && C<='9') && C!='_') return false;
    return true;
}
bool FHorizonSteamRules::ReadSteamApiNames(const TSharedPtr<FJsonObject>& Json,TArray<FString>& Out)
{
    Out.Reset();
    const auto Field=Json?Json->TryGetField(TEXT("newlyUnlockedSteamApiNames")):nullptr;
    if (!Field || Field->IsNull()) return true;
    if (Field->Type!=EJson::Array) return false;
    for (const auto& V:Field->AsArray())
    {
        FString Name;
        if (!V || V->Type!=EJson::String || !V->TryGetString(Name) || !IsSteamApiName(Name)) { Out.Reset(); return false; }
        Out.Add(Name);
    }
    return true;
}
