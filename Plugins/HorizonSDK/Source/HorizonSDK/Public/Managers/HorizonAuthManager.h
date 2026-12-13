// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "HorizonTypes.h"
#include "Models/HorizonUserData.h"
#include "Models/HorizonSteam.h"
#include "Http/HorizonHttpClient.h"
#include "HorizonAuthManager.generated.h"

/** Called with immutable credentials from this signup response, before follow-up sign-in.
 * Return false if the caller cannot durably preserve them. Existing signup calls need no observer. */
DECLARE_DELEGATE_RetVal_TwoParams(bool, FOnAnonymousIdentityIssued, const FString&, const FHorizonUserData&);

/**
 * Manages all authentication flows for the horizOn SDK.
 *
 * Supports anonymous, email, and Google sign-up / sign-in.
 * Handles session caching (via UHorizonSessionSave) and session
 * restoration so that returning players are logged in automatically.
 */
UCLASS(BlueprintType)
class HORIZONSDK_API UHorizonAuthManager : public UObject
{
	GENERATED_BODY()

public:
	/** Called by UHorizonSubsystem::Initialize(). */
	void Initialize(UHorizonHttpClient* InHttpClient);

	// --- Sign Up ---

	/**
	 * Register a new anonymous user and sign in with the server-issued token.
	 * @param DisplayName  Visible username.
	 * @param OnComplete   Called with true on success.
	 * @param AnonymousToken  Deprecated and ignored. Use SignInAnonymous for an existing account.
	 */
	void SignUpAnonymous(const FString& DisplayName, FOnAuthComplete OnComplete, const FString& AnonymousToken = TEXT(""), FOnAnonymousIdentityIssued OnIssued = FOnAnonymousIdentityIssued());

	/** Register with email and password. */
	void SignUpEmail(const FString& Email, const FString& Password, const FString& Username, FOnAuthComplete OnComplete);

	/** Register with a Google authorization code. */
	void SignUpGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, const FString& Username, FOnAuthComplete OnComplete);

	/**
	 * Register a new user with an Apple identity token.
	 *
	 * Use this overload if the game already integrates an Apple Sign-In plugin of its own
	 * and just needs to forward the obtained token to horizOn. For a complete drop-in flow
	 * (native iOS sheet + web fallback) call SignInWithApple() instead.
	 *
	 * @param IdentityToken  JWT returned by Apple after user consent. Must not be empty.
	 * @param FirstName      Optional Apple first-login-only profile data.
	 * @param LastName       Optional Apple first-login-only profile data.
	 * @param Username       Optional SDK-side username override (server falls back to a derived value).
	 * @param OnComplete     Called with true on AUTHENTICATED.
	 */
	void SignUpApple(const FString& IdentityToken, const FString& FirstName, const FString& LastName, const FString& Username, FOnAuthComplete OnComplete);

	// --- Sign In ---

	/** Sign in with email and password. */
	void SignInEmail(const FString& Email, const FString& Password, FOnAuthComplete OnComplete);

	/** Sign in with an existing anonymous token. */
	void SignInAnonymous(const FString& AnonymousToken, FOnAuthComplete OnComplete);

	/** Sign in with a Google authorization code. */
	void SignInGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, FOnAuthComplete OnComplete);

	/** Sign in an existing Apple-registered user with a pre-obtained identity token. */
	void SignInApple(const FString& IdentityToken, FOnAuthComplete OnComplete);

	/**
	 * Convenience end-to-end flow:
	 *  - PLATFORM_IOS: opens the native ASAuthorizationController sheet via the
	 *    HorizonAppleSignInBridge, harvests the identity token, then calls SignInApple
	 *    (falling through to SignUpApple on USER_NOT_FOUND).
	 *  - All other platforms: launches the system browser to Apple's authorization page
	 *    (Services-ID-based OAuth) via FPlatformProcess::LaunchURL. The customer's game must
	 *    register the configured redirect URI scheme so the callback arrives back in-app.
	 *
	 * On any failure (no Apple plugin, no Services ID configured, user cancel, etc.) OnComplete
	 * is invoked with bSuccess = false. The auth state is left untouched.
	 */
	void SignInWithApple(FOnAuthComplete OnComplete);

	/**
	 * Sign in with a Steam Web API ticket and create the user on the first start.
	 * Request the ticket with ISteamUser::GetAuthTicketForWebApi(HORIZON_STEAM_TICKET_IDENTITY) and pass
	 * the bytes as hex. Request a fresh ticket for every call: the SDK sends it once and never retries.
	 * @param TicketHex         Ticket bytes as hex string, 1 to 4096 characters.
	 * @param DisplayName       Optional, used as the horizOn name only when the user is created.
	 * @param bCreateIfMissing  Create the user when no user has this Steam ID yet. Otherwise USER_NOT_FOUND.
	 * @param OnComplete        Result carries bCreated and SteamId. Codes: see FOnSteamAuthComplete.
	 */
	void SignInSteam(const FString& TicketHex, const FString& DisplayName, bool bCreateIfMissing, FOnSteamAuthComplete OnComplete);

	/** Restore a previous anonymous session from disk and verify with the server. */
	void RestoreAnonymousSession(FOnAuthComplete OnComplete);

	/**
	 * Guest start: restores the stored guest when a cached anonymous token exists, otherwise
	 * creates a new guest. A failed restore (network error, timeout) never creates another
	 * player as a fallback, because the progress of the stored guest would be orphaned.
	 * Creating a new guest after a failed restore is an explicit decision of the game.
	 */
	void QuickSignInAnonymous(const FString& DisplayName, FOnAuthComplete OnComplete);

	/** Restore a previous session from disk and verify with the server. */
	UE_DEPRECATED(5.5, "Use RestoreAnonymousSession instead.")
	void RestoreSession(FOnAuthComplete OnComplete);

	/** Verify the current session token is still valid server-side. */
	void CheckAuth(FOnAuthComplete OnComplete);

	// --- Link accounts ---
	// A guest becomes an account of the linked type. A signed-in non guest adds a provider it does not
	// have yet and keeps its sign in method. The user ID stays the same in both cases.
	// A provider the user already has fails with PROVIDER_ALREADY_SET, one owned by another user with PROVIDER_ALREADY_LINKED.
	// For a non guest only the new provider's fields change: email and verification only on LinkEmail.
	// A response for a user or session that changed meanwhile is dropped and fails with SESSION_CHANGED.

	/**
	 * Link email and password to the signed-in user, keeping the same user ID.
	 * The server sends a verification email, so bIsEmailVerified stays false until verified.
	 * OnComplete receives false and the server message on failure (e.g. email already taken, provider already set, weak password).
	 */
	void LinkEmail(const FString& Email, const FString& Password, FOnRequestComplete OnComplete);

	/** Link Google to the signed-in user, keeping the same user ID. */
	void LinkGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, FOnRequestComplete OnComplete);

	/** Link Apple to the signed-in user, keeping the same user ID. */
	void LinkApple(const FString& IdentityToken, FOnRequestComplete OnComplete);

	/**
	 * Link Steam to the signed-in user (guest or not), keeping the same user ID. Pass a fresh Web API
	 * ticket for HORIZON_STEAM_TICKET_IDENTITY as hex. Sent once, never retried. Result carries SteamId.
	 */
	void LinkSteam(const FString& TicketHex, FOnSteamAuthComplete OnComplete);

	// --- State ---

	/** Returns true if a user is currently signed in (has a valid user ID and token). */
	UFUNCTION(BlueprintPure, Category = "horizOn|Auth")
	bool IsSignedIn() const;

	/** Returns the current user data (empty if not signed in). */
	UFUNCTION(BlueprintPure, Category = "horizOn|Auth")
	FHorizonUserData GetCurrentUser() const;

	/** Sign out the current user and clear the in-memory session. */
	UFUNCTION(BlueprintCallable, Category = "horizOn|Auth")
	void SignOut();

	// --- Account management ---

	/** Change the display name of the signed-in user. */
	void ChangeName(const FString& NewName, FOnRequestComplete OnComplete);

	/** Request a password-reset email. */
	void ForgotPassword(const FString& Email, FOnRequestComplete OnComplete);

	/** Verify an email address with a server-issued token. */
	void VerifyEmail(const FString& Token, FOnRequestComplete OnComplete);

	/** Reset password using a server-issued token. */
	void ResetPassword(const FString& Token, const FString& NewPassword, FOnRequestComplete OnComplete);

	// --- Token helpers ---

	/** Returns true if a cached anonymous token exists on disk. */
	bool HasCachedAnonymousToken() const;

	/** Returns the cached anonymous token from disk (empty if none). */
	FString GetCachedAnonymousToken() const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "horizOn|Auth|Events")
	FOnHorizonUserSignedIn OnUserSignedIn;

	UPROPERTY(BlueprintAssignable, Category = "horizOn|Auth|Events")
	FOnHorizonUserSignedOut OnUserSignedOut;

private:
	UPROPERTY()
	UHorizonHttpClient* HttpClient;

	FHorizonUserData CurrentUser;

	/** Common handler for all auth responses (signup / signin). */
	void HandleAuthResponse(const FHorizonNetworkResponse& Response, FOnAuthComplete OnComplete);

	/** Shared by all Link methods: adds userId and sessionToken, posts to /link and updates the current user.
	 * The body type decides the transport: STEAM is sent exactly once. A response that arrives after the user
	 * or session changed is dropped with SESSION_CHANGED. */
	void LinkAccount(TSharedRef<FJsonObject> Body, FOnRequestComplete OnComplete, FOnSteamAuthComplete OnSteamComplete = FOnSteamAuthComplete());

	/** Persist the current session to disk via UHorizonSessionSave. */
	void CacheSession();

	/** Clear in-memory session state (does NOT delete the save file). */
	void ClearSession();
};
