// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Models/HorizonSteam.h"
#include "HorizonAsync_Auth.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAuthAsyncSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAuthAsyncFailure, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSteamAuthAsyncResult, const FHorizonSteamAuthResult&, Result, const FString&, Code, const FString&, Message);

/**
 * Async Blueprint nodes for horizOn authentication.
 *
 * Provides factory methods for all supported auth flows:
 * anonymous sign-up/in, email sign-up/in, and session restoration.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_Auth : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnAuthAsyncSuccess OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnAuthAsyncFailure OnFailure;

	/** Register a new anonymous user. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign Up Anonymous"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignUpAnonymous(const UObject* WorldContextObject, const FString& DisplayName);

	/** Register with email and password. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign Up Email"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignUpEmail(const UObject* WorldContextObject, const FString& Email, const FString& Password, const FString& Username);

	/** Sign in with email and password. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign In Email"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignInEmail(const UObject* WorldContextObject, const FString& Email, const FString& Password);

	/** Sign in with an existing anonymous token. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign In Anonymous"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignInAnonymous(const UObject* WorldContextObject, const FString& AnonymousToken);

	/** Restore a previous anonymous session from disk. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Restore Anonymous Session"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* RestoreAnonymousSession(const UObject* WorldContextObject);

	/** Restore a previous session from disk. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Restore Session", DeprecatedFunction, DeprecationMessage = "Use Restore Anonymous Session instead."), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* RestoreSession(const UObject* WorldContextObject);

	/**
	 * Register a new user with a pre-obtained Apple identity token.
	 * Use this if the game already integrates an Apple Sign-In plugin of its own.
	 */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign Up With Apple"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignUpApple(const UObject* WorldContextObject, const FString& IdentityToken, const FString& FirstName, const FString& LastName, const FString& Username);

	/** Sign in an existing Apple-registered user with a pre-obtained identity token. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign In With Apple"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignInApple(const UObject* WorldContextObject, const FString& IdentityToken);

	/**
	 * Convenience drop-in node — opens the native Apple sheet on iOS, falls through to
	 * a system-browser OAuth on other platforms, then performs sign-in/sign-up.
	 */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign In With Apple (Native)"), Category = "horizOn|Auth")
	static UHorizonAsync_Auth* SignInWithApple(const UObject* WorldContextObject);

	virtual void Activate() override;

private:
	/** Which auth operation to perform. */
	enum class EAuthOp : uint8
	{
		SignUpAnonymous,
		SignUpEmail,
		SignInEmail,
		SignInAnonymous,
		RestoreSession,
		SignUpApple,
		SignInApple,
		SignInWithApple
	};

	TWeakObjectPtr<const UObject> WorldContext;
	EAuthOp Operation;

	// Stored parameters
	FString ParamDisplayName;
	FString ParamEmail;
	FString ParamPassword;
	FString ParamUsername;
	FString ParamAnonymousToken;
	FString ParamAppleIdentityToken;
	FString ParamAppleFirstName;
	FString ParamAppleLastName;

	void HandleAuthResult(bool bSuccess);
};

/**
 * Async Blueprint nodes for Steam sign in and Steam linking. Pass a fresh Web API ticket requested with
 * the identity of GetSteamTicketIdentity, as hex. OnFailure carries the code, for example
 * INVALID_STEAM_TICKET, STEAM_NOT_OWNED, STEAM_UNAVAILABLE, PROVIDER_ALREADY_LINKED or NOT_SUPPORTED.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_SteamAuth : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnSteamAuthAsyncResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnSteamAuthAsyncResult OnFailure;

	/** Sign in with Steam, creating the user on the first start when bCreateIfMissing is set. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Sign In Steam"), Category = "horizOn|Auth|Steam")
	static UHorizonAsync_SteamAuth* SignInSteam(const UObject* WorldContextObject, const FString& TicketHex, const FString& DisplayName, bool bCreateIfMissing = true);

	/** Link Steam to the signed-in user, guest or not, keeping the same user ID. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Link Steam"), Category = "horizOn|Auth|Steam")
	static UHorizonAsync_SteamAuth* LinkSteam(const UObject* WorldContextObject, const FString& TicketHex);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	bool bLink = false;
	bool bParamCreateIfMissing = true;
	FString ParamTicketHex;
	FString ParamDisplayName;

	void HandleResult(bool bSuccess, const FHorizonSteamAuthResult& Result, const FString& Code, const FString& Message);
};
