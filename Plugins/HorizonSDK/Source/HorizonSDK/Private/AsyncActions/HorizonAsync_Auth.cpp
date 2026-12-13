// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "AsyncActions/HorizonAsync_Auth.h"
#include "HorizonBlueprintLibrary.h"
#include "HorizonSubsystem.h"
#include "Managers/HorizonAuthManager.h"

// ============================================================
// Factory methods
// ============================================================

UHorizonAsync_Auth* UHorizonAsync_Auth::SignUpAnonymous(const UObject* WorldContextObject, const FString& DisplayName)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignUpAnonymous;
	Action->ParamDisplayName = DisplayName;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignUpEmail(const UObject* WorldContextObject, const FString& Email, const FString& Password, const FString& Username)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignUpEmail;
	Action->ParamEmail = Email;
	Action->ParamPassword = Password;
	Action->ParamUsername = Username;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignInEmail(const UObject* WorldContextObject, const FString& Email, const FString& Password)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignInEmail;
	Action->ParamEmail = Email;
	Action->ParamPassword = Password;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignInAnonymous(const UObject* WorldContextObject, const FString& AnonymousToken)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignInAnonymous;
	Action->ParamAnonymousToken = AnonymousToken;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::RestoreAnonymousSession(const UObject* WorldContextObject)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::RestoreSession;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::RestoreSession(const UObject* WorldContextObject)
{
	return RestoreAnonymousSession(WorldContextObject);
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignUpApple(const UObject* WorldContextObject, const FString& IdentityToken, const FString& FirstName, const FString& LastName, const FString& Username)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignUpApple;
	Action->ParamAppleIdentityToken = IdentityToken;
	Action->ParamAppleFirstName = FirstName;
	Action->ParamAppleLastName = LastName;
	Action->ParamUsername = Username;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignInApple(const UObject* WorldContextObject, const FString& IdentityToken)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignInApple;
	Action->ParamAppleIdentityToken = IdentityToken;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_Auth* UHorizonAsync_Auth::SignInWithApple(const UObject* WorldContextObject)
{
	UHorizonAsync_Auth* Action = NewObject<UHorizonAsync_Auth>();
	Action->WorldContext = WorldContextObject;
	Action->Operation = EAuthOp::SignInWithApple;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

// ============================================================
// Activate
// ============================================================

void UHorizonAsync_Auth::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Auth)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Auth manager not found."));
		SetReadyToDestroy();
		return;
	}

	FOnAuthComplete Callback = FOnAuthComplete::CreateUObject(this, &UHorizonAsync_Auth::HandleAuthResult);

	switch (Operation)
	{
	case EAuthOp::SignUpAnonymous:
		Subsystem->Auth->SignUpAnonymous(ParamDisplayName, Callback);
		break;
	case EAuthOp::SignUpEmail:
		Subsystem->Auth->SignUpEmail(ParamEmail, ParamPassword, ParamUsername, Callback);
		break;
	case EAuthOp::SignInEmail:
		Subsystem->Auth->SignInEmail(ParamEmail, ParamPassword, Callback);
		break;
	case EAuthOp::SignInAnonymous:
		Subsystem->Auth->SignInAnonymous(ParamAnonymousToken, Callback);
		break;
	case EAuthOp::RestoreSession:
		Subsystem->Auth->RestoreAnonymousSession(Callback);
		break;
	case EAuthOp::SignUpApple:
		Subsystem->Auth->SignUpApple(ParamAppleIdentityToken, ParamAppleFirstName, ParamAppleLastName, ParamUsername, Callback);
		break;
	case EAuthOp::SignInApple:
		Subsystem->Auth->SignInApple(ParamAppleIdentityToken, Callback);
		break;
	case EAuthOp::SignInWithApple:
		Subsystem->Auth->SignInWithApple(Callback);
		break;
	}
}

void UHorizonAsync_Auth::HandleAuthResult(bool bSuccess)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast();
	}
	else
	{
		OnFailure.Broadcast(TEXT("Authentication failed."));
	}
	SetReadyToDestroy();
}

// ============================================================
// Steam
// ============================================================

UHorizonAsync_SteamAuth* UHorizonAsync_SteamAuth::SignInSteam(const UObject* WorldContextObject, const FString& TicketHex, const FString& DisplayName, bool bCreateIfMissing)
{
	UHorizonAsync_SteamAuth* Action = NewObject<UHorizonAsync_SteamAuth>();
	Action->WorldContext = WorldContextObject;
	Action->ParamTicketHex = TicketHex;
	Action->ParamDisplayName = DisplayName;
	Action->bParamCreateIfMissing = bCreateIfMissing;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UHorizonAsync_SteamAuth* UHorizonAsync_SteamAuth::LinkSteam(const UObject* WorldContextObject, const FString& TicketHex)
{
	UHorizonAsync_SteamAuth* Action = NewObject<UHorizonAsync_SteamAuth>();
	Action->WorldContext = WorldContextObject;
	Action->ParamTicketHex = TicketHex;
	Action->bLink = true;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_SteamAuth::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Auth)
	{
		HandleResult(false, FHorizonSteamAuthResult(), TEXT("SDK_NOT_READY"), TEXT("horizOn Subsystem or Auth manager not found."));
		return;
	}

	FOnSteamAuthComplete Callback = FOnSteamAuthComplete::CreateUObject(this, &UHorizonAsync_SteamAuth::HandleResult);
	if (bLink)
	{
		Subsystem->Auth->LinkSteam(ParamTicketHex, Callback);
	}
	else
	{
		Subsystem->Auth->SignInSteam(ParamTicketHex, ParamDisplayName, bParamCreateIfMissing, Callback);
	}
}

void UHorizonAsync_SteamAuth::HandleResult(bool bSuccess, const FHorizonSteamAuthResult& Result, const FString& Code, const FString& Message)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Result, Code, Message);
	}
	else
	{
		OnFailure.Broadcast(Result, Code, Message);
	}
	SetReadyToDestroy();
}
