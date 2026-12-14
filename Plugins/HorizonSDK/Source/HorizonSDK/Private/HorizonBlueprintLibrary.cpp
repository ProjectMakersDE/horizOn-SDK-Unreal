// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "HorizonBlueprintLibrary.h"
#include "HorizonSubsystem.h"
#include "Managers/HorizonAuthManager.h"
#include "Managers/HorizonCrashManager.h"
#include "Managers/HorizonGiftCodeManager.h"
#include "Managers/HorizonPlayerProfileManager.h"
#include "Managers/HorizonValidatedActionsManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"

FHorizonInboxSource UHorizonBlueprintLibrary::GetInboxSource(const FHorizonInboxEntry& Entry)
{ FHorizonInboxSource Source; Entry.TryGetSource(Source); return Source; }
bool UHorizonBlueprintLibrary::GetInboxFreeText(const FHorizonInboxEntry& Entry,FString& Text)
{ Text.Reset(); return Entry.TryGetFreeText(Text); }
bool UHorizonBlueprintLibrary::CanClaimInboxEntry(const FHorizonInboxEntry& Entry)
{ return Entry.CanClaim(); }

FString UHorizonBlueprintLibrary::GetSteamTicketIdentity()
{
	return FString(HORIZON_STEAM_TICKET_IDENTITY);
}

UHorizonSubsystem* UHorizonBlueprintLibrary::GetHorizonSubsystem(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
	if (!GI)
	{
		return nullptr;
	}

	return GI->GetSubsystem<UHorizonSubsystem>();
}

bool UHorizonBlueprintLibrary::IsHorizonConnected(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	return Subsystem ? Subsystem->IsConnected() : false;
}

bool UHorizonBlueprintLibrary::IsHorizonSignedIn(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->Auth)
	{
		return false;
	}
	return Subsystem->Auth->IsSignedIn();
}

FHorizonUserData UHorizonBlueprintLibrary::GetHorizonCurrentUser(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->Auth)
	{
		return FHorizonUserData();
	}
	return Subsystem->Auth->GetCurrentUser();
}

void UHorizonBlueprintLibrary::HorizonStartCrashCapture(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (Subsystem && Subsystem->Crashes)
	{
		Subsystem->Crashes->StartCapture();
	}
}

void UHorizonBlueprintLibrary::HorizonStopCrashCapture(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (Subsystem && Subsystem->Crashes)
	{
		Subsystem->Crashes->StopCapture();
	}
}

void UHorizonBlueprintLibrary::HorizonRecordBreadcrumb(const UObject* WorldContextObject, const FString& Type, const FString& Message)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (Subsystem && Subsystem->Crashes)
	{
		Subsystem->Crashes->RecordBreadcrumb(Type, Message);
	}
}

void UHorizonBlueprintLibrary::HorizonSetCrashCustomKey(const UObject* WorldContextObject, const FString& Key, const FString& Value)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (Subsystem && Subsystem->Crashes)
	{
		Subsystem->Crashes->SetCustomKey(Key, Value);
	}
}

FHorizonPlayerProfileResult UHorizonBlueprintLibrary::GetHorizonCurrentPlayerProfile(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->PlayerProfile)
	{
		return FHorizonPlayerProfileResult();
	}
	return Subsystem->PlayerProfile->GetCurrentProfile();
}

TArray<FHorizonCosmetic> UHorizonBlueprintLibrary::GetHorizonCosmeticsOfType(const FHorizonPlayerProfileResult& Result, const FString& Type)
{
	return Result.GetCosmetics(Type);
}

bool UHorizonBlueprintLibrary::IsHorizonCosmeticAvailable(const FHorizonPlayerProfileResult& Result, const FString& CosmeticId)
{
	return Result.IsAvailable(CosmeticId);
}

TArray<FString> UHorizonBlueprintLibrary::GetHorizonLastGrantedUnlocks(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->GiftCodes)
	{
		return TArray<FString>();
	}
	return Subsystem->GiftCodes->GetLastGrantedUnlocks();
}

FHorizonValidatedRun UHorizonBlueprintLibrary::GetHorizonCurrentValidatedRun(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->ValidatedActions)
	{
		return FHorizonValidatedRun();
	}
	return Subsystem->ValidatedActions->GetCurrentRun();
}

FHorizonPlayerState UHorizonBlueprintLibrary::GetHorizonValidatedPlayerState(const UObject* WorldContextObject)
{
	UHorizonSubsystem* Subsystem = GetHorizonSubsystem(WorldContextObject);
	if (!Subsystem || !Subsystem->ValidatedActions)
	{
		return FHorizonPlayerState();
	}
	return Subsystem->ValidatedActions->GetCurrentState();
}

int64 UHorizonBlueprintLibrary::GetHorizonValidatedBalance(const FHorizonPlayerState& State, const FString& Key)
{
	return State.GetBalance(Key);
}

bool UHorizonBlueprintLibrary::FindHorizonValidatedValue(const FHorizonPlayerState& State, const FString& Key, FHorizonPlayerStateValue& Value)
{
	const FHorizonPlayerStateValue* Found = State.FindValue(Key);
	if (!Found)
	{
		Value = FHorizonPlayerStateValue();
		return false;
	}
	Value = *Found;
	return true;
}

bool UHorizonBlueprintLibrary::IsHorizonValueFullyCredited(const FHorizonPlayerStateValue& Value)
{
	return Value.IsFullyCredited();
}
