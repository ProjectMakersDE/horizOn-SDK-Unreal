// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Managers/HorizonAuthManager.h"
#include "HorizonSDKModule.h"
#include "HorizonSessionSave.h"
#include "Dom/JsonObject.h"
#include "GenericPlatform/GenericPlatformProcess.h"
#include "HAL/PlatformProcess.h"

#if PLATFORM_IOS
#include "iOS/HorizonAppleSignInBridge.h"
#endif

namespace
{
	/** True when the body reports an authStatus other than AUTHENTICATED. */
	bool HasFailedAuthStatus(const FHorizonNetworkResponse& Response)
	{
		FString Status;
		return Response.JsonData.IsValid() && Response.JsonData->TryGetStringField(TEXT("authStatus"), Status) &&
			!Status.IsEmpty() && Status != TEXT("AUTHENTICATED");
	}

	/**
	 * Error code of a failed Steam sign in or link: the server authStatus, NOT_SUPPORTED for a backend
	 * without Steam (simpleServer answers an unknown sign in type with 400 BAD_REQUEST and an unknown
	 * route with 404 NOT_FOUND, Cloud-only features with 501 NOT_SUPPORTED), otherwise the HTTP mapping.
	 */
	FString SteamFailureCode(const FHorizonNetworkResponse& Response)
	{
		FString Status;
		if (Response.JsonData.IsValid() && Response.JsonData->TryGetStringField(TEXT("authStatus"), Status) &&
			!Status.IsEmpty() && Status != TEXT("AUTHENTICATED"))
		{
			return Status;
		}
		const FString& Code = Response.ServerErrorCode;
		if (Response.StatusCode == 501 || Code == TEXT("NOT_SUPPORTED") ||
			(Response.StatusCode == 404 && (Code.IsEmpty() || Code == TEXT("NOT_FOUND"))) ||
			(Response.StatusCode == 400 && Code == TEXT("BAD_REQUEST")))
		{
			return TEXT("NOT_SUPPORTED");
		}
		if (Response.bSuccess)
		{
			return TEXT("INVALID_RESPONSE");
		}
		return Response.GetErrorCodeString();
	}
}

// ============================================================
// Initialization
// ============================================================

void UHorizonAuthManager::Initialize(UHorizonHttpClient* InHttpClient)
{
	HttpClient = InHttpClient;
	UE_LOG(LogHorizonSDK, Log, TEXT("HorizonAuthManager initialized."));
}

// ============================================================
// Sign Up
// ============================================================

void UHorizonAuthManager::SignUpAnonymous(const FString& DisplayName, FOnAuthComplete OnComplete, const FString& AnonymousToken, FOnAnonymousIdentityIssued OnIssued)
{
	if (!AnonymousToken.IsEmpty())
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("SignUpAnonymous -- The token argument is ignored. Use SignInAnonymous for an existing account."));
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("ANONYMOUS"));
	if (!DisplayName.IsEmpty())
	{
		Body->SetStringField(TEXT("username"), DisplayName);
	}

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	const FString IssuingProject = HttpClient->GetApiKey();
	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signup"), false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete, OnIssued, IssuingProject](const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}
				FString IssuedToken;
				if (!Response.bSuccess || !Response.JsonData.IsValid() ||
					!Response.JsonData->TryGetStringField(TEXT("anonymousToken"), IssuedToken) || IssuedToken.IsEmpty())
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("SignUpAnonymous -- Signup failed or did not return an anonymous token."));
					OnComplete.ExecuteIfBound(false);
					return;
				}

				// Cache the server-issued identity before sign-in, and offer its immutable
				// response scope to callers that also keep a project-bound recovery record.
				Self->ClearSession();
				Response.JsonData->TryGetStringField(TEXT("userId"), Self->CurrentUser.UserId);
				Response.JsonData->TryGetStringField(TEXT("username"), Self->CurrentUser.DisplayName);
				Self->CurrentUser.AnonymousToken = IssuedToken;
				Self->CurrentUser.bIsAnonymous = true;
				Self->CacheSession();
				const FHorizonUserData Issued = Self->CurrentUser;
				const uint64 BeforeObserver = Self->HttpClient->GetRequestContextEpoch();
				if (OnIssued.IsBound() && !OnIssued.Execute(IssuingProject, Issued))
				{
					OnComplete.ExecuteIfBound(false); return;
				}

				if (Self->HttpClient->GetRequestContextEpoch() != BeforeObserver || Self->HttpClient->GetApiKey() != IssuingProject)
				{ OnComplete.ExecuteIfBound(false); return; }

				FString AccessToken;
				if (Response.JsonData->TryGetStringField(TEXT("accessToken"), AccessToken) && !AccessToken.IsEmpty())
				{
					Self->HandleAuthResponse(Response, OnComplete);
				}
				else
				{
					Self->SignInAnonymous(IssuedToken, OnComplete);
				}
			}));
}

void UHorizonAuthManager::SignUpEmail(const FString& Email, const FString& Password, const FString& Username, FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("EMAIL"));
	if (!Email.IsEmpty())
	{
		Body->SetStringField(TEXT("email"), Email);
	}
	if (!Password.IsEmpty())
	{
		Body->SetStringField(TEXT("password"), Password);
	}
	if (!Username.IsEmpty())
	{
		Body->SetStringField(TEXT("username"), Username);
	}

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signup"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

void UHorizonAuthManager::SignUpGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, const FString& Username, FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("GOOGLE"));
	if (!GoogleAuthCode.IsEmpty())
	{
		Body->SetStringField(TEXT("googleAuthorizationCode"), GoogleAuthCode);
	}
	if (!RedirectUri.IsEmpty())
	{
		Body->SetStringField(TEXT("googleRedirectUri"), RedirectUri);
	}
	if (!Username.IsEmpty())
	{
		Body->SetStringField(TEXT("username"), Username);
	}

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signup"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

void UHorizonAuthManager::SignUpApple(const FString& IdentityToken, const FString& FirstName, const FString& LastName, const FString& Username, FOnAuthComplete OnComplete)
{
	if (IdentityToken.IsEmpty())
	{
		UE_LOG(LogHorizonSDK, Error, TEXT("SignUpApple -- IdentityToken is empty."));
		OnComplete.ExecuteIfBound(false);
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("APPLE"));
	Body->SetStringField(TEXT("appleIdentityToken"), IdentityToken);
	if (!FirstName.IsEmpty())
	{
		Body->SetStringField(TEXT("appleFirstName"), FirstName);
	}
	if (!LastName.IsEmpty())
	{
		Body->SetStringField(TEXT("appleLastName"), LastName);
	}
	if (!Username.IsEmpty())
	{
		Body->SetStringField(TEXT("username"), Username);
	}

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signup"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

// ============================================================
// Sign In
// ============================================================

void UHorizonAuthManager::SignInEmail(const FString& Email, const FString& Password, FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("EMAIL"));
	if (!Email.IsEmpty())
	{
		Body->SetStringField(TEXT("email"), Email);
	}
	if (!Password.IsEmpty())
	{
		Body->SetStringField(TEXT("password"), Password);
	}

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signin"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

void UHorizonAuthManager::SignInAnonymous(const FString& AnonymousToken, FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("ANONYMOUS"));
	if (!AnonymousToken.IsEmpty())
	{
		Body->SetStringField(TEXT("anonymousToken"), AnonymousToken);
	}

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signin"), false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, AnonymousToken, OnComplete](const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}
				if (Response.bSuccess && Response.JsonData.IsValid())
				{
					// SignInResponse omits the anonymous identity fields.
					Response.JsonData->SetStringField(TEXT("anonymousToken"), AnonymousToken);
					Response.JsonData->SetBoolField(TEXT("isAnonymous"), true);
					Response.JsonData->SetBoolField(TEXT("isVerified"), true);
				}
				Self->HandleAuthResponse(Response, OnComplete);
			}));
}

void UHorizonAuthManager::SignInGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("GOOGLE"));
	if (!GoogleAuthCode.IsEmpty())
	{
		Body->SetStringField(TEXT("googleAuthorizationCode"), GoogleAuthCode);
	}
	if (!RedirectUri.IsEmpty())
	{
		Body->SetStringField(TEXT("googleRedirectUri"), RedirectUri);
	}

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signin"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

void UHorizonAuthManager::SignInApple(const FString& IdentityToken, FOnAuthComplete OnComplete)
{
	if (IdentityToken.IsEmpty())
	{
		UE_LOG(LogHorizonSDK, Error, TEXT("SignInApple -- IdentityToken is empty."));
		OnComplete.ExecuteIfBound(false);
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("APPLE"));
	Body->SetStringField(TEXT("appleIdentityToken"), IdentityToken);

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/signin"), false,
		FOnHttpResponse::CreateUObject(this, &UHorizonAuthManager::HandleAuthResponse, OnComplete));
}

void UHorizonAuthManager::SignInSteam(const FString& TicketHex, const FString& DisplayName, bool bCreateIfMissing, FOnSteamAuthComplete OnComplete)
{
	if (!FHorizonSteamRules::IsTicketHex(TicketHex))
	{
		OnComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), TEXT("INVALID_REQUEST"), TEXT("Steam ticket must be 1 to 4096 hex characters."));
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("STEAM"));
	Body->SetStringField(TEXT("steamTicket"), TicketHex);
	Body->SetBoolField(TEXT("createIfMissing"), bCreateIfMissing);
	if (!DisplayName.IsEmpty())
	{
		Body->SetStringField(TEXT("displayName"), DisplayName);
	}

	// A Steam ticket is validated once, so the request is sent exactly once and never retried.
	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	HttpClient->JsonOnce(Body, TEXT("api/v1/app/user-management/signin"), false, false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete](const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}
				FString AccessToken, UserId;
				if (!Response.bSuccess || HasFailedAuthStatus(Response) || !Response.JsonData.IsValid() ||
					!Response.JsonData->TryGetStringField(TEXT("accessToken"), AccessToken) || AccessToken.IsEmpty() ||
					!Response.JsonData->TryGetStringField(TEXT("userId"), UserId) || UserId.IsEmpty())
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("SignInSteam failed: %s"), *Response.ErrorMessage);
					OnComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), SteamFailureCode(Response), Response.ErrorMessage);
					return;
				}

				// SignInResponse omits the guest flags. A Steam user is never a guest.
				const TSharedPtr<FJsonObject>& Json = Response.JsonData;
				if (!Json->HasField(TEXT("isAnonymous")))
				{
					Json->SetBoolField(TEXT("isAnonymous"), false);
				}
				if (!Json->HasField(TEXT("isVerified")))
				{
					Json->SetBoolField(TEXT("isVerified"), false);
				}
				Self->CurrentUser.UpdateFromAuthResponse(Json);
				Self->CurrentUser.AuthType = EHorizonAuthType::Steam;
				// The response carries no anonymousToken. Drop a previous guest's recovery token so the
				// cache cannot restore that guest instead of the Steam user.
				Self->CurrentUser.AnonymousToken.Empty();
				Self->HttpClient->SetSessionToken(Self->CurrentUser.AccessToken);
				Self->CacheSession();
				Self->OnUserSignedIn.Broadcast();

				FHorizonSteamAuthResult Result;
				Json->TryGetBoolField(TEXT("created"), Result.bCreated);
				Result.SteamId = Self->CurrentUser.SteamId;
				UE_LOG(LogHorizonSDK, Log, TEXT("User signed in with Steam: %s (created=%s)"), *Self->CurrentUser.UserId, Result.bCreated ? TEXT("true") : TEXT("false"));
				OnComplete.ExecuteIfBound(true, Result, TEXT(""), TEXT(""));
			}));
}

void UHorizonAuthManager::SignInWithApple(FOnAuthComplete OnComplete)
{
#if PLATFORM_IOS
	// Native iOS path -- drive ASAuthorizationController via the Objective-C++ bridge,
	// then attempt SignInApple, falling through to SignUpApple on USER_NOT_FOUND.
	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	FOnAuthComplete CapturedOnComplete = OnComplete;

	HorizonAppleSignInBridge::StartSignIn(
		[WeakSelf, CapturedOnComplete](bool bSuccess, const FString& IdentityToken, const FString& FirstName, const FString& LastName, const FString& ErrorCode)
		{
			UHorizonAuthManager* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (!bSuccess || IdentityToken.IsEmpty())
			{
				UE_LOG(LogHorizonSDK, Warning, TEXT("SignInWithApple -- native sheet failed: %s"), *ErrorCode);
				CapturedOnComplete.ExecuteIfBound(false);
				return;
			}

			// First try sign-in. If the user is unknown, fall through to sign-up so the
			// caller does not need to know whether this Apple ID has used the API key before.
			Self->SignInApple(IdentityToken, FOnAuthComplete::CreateLambda(
				[WeakSelf, CapturedOnComplete, IdentityToken, FirstName, LastName](bool bSignInOk)
				{
					UHorizonAuthManager* Inner = WeakSelf.Get();
					if (!Inner)
					{
						return;
					}

					if (bSignInOk)
					{
						CapturedOnComplete.ExecuteIfBound(true);
						return;
					}

					Inner->SignUpApple(IdentityToken, FirstName, LastName, FString(), CapturedOnComplete);
				}));
		});
#else
	// Non-iOS fallback. The full OAuth round-trip needs a customer-supplied redirect URI
	// scheme that the game's platform layer can intercept; the SDK cannot complete that
	// loop on its own. We launch the system browser so the customer can plug in their own
	// post-redirect handler and then call SignInApple/SignUpApple with the resulting token.
	UE_LOG(LogHorizonSDK, Warning,
		TEXT("SignInWithApple -- non-iOS platform: SDK cannot harvest the identity token automatically. ")
		TEXT("Launch the Apple authorize URL manually, capture the redirect, and call SignInApple/SignUpApple."));
	OnComplete.ExecuteIfBound(false);
#endif
}

// ============================================================
// Session management
// ============================================================

void UHorizonAuthManager::RestoreAnonymousSession(FOnAuthComplete OnComplete)
{
	UHorizonSessionSave* Save = UHorizonSessionSave::LoadFromDisk();
	if (!Save)
	{
		UE_LOG(LogHorizonSDK, Log, TEXT("RestoreAnonymousSession -- No saved session found."));
		OnComplete.ExecuteIfBound(false);
		return;
	}
	// Without a selected host the check fails locally and would discard a valid cached session.
	if (!HttpClient || HttpClient->GetActiveHost().IsEmpty())
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("RestoreAnonymousSession -- Not connected. Call ConnectToServer and wait for OnConnected first."));
		OnComplete.ExecuteIfBound(false);
		return;
	}
	if (Save->CachedUserId.IsEmpty() || Save->CachedAccessToken.IsEmpty())
	{
		if (!Save->CachedAnonymousToken.IsEmpty())
		{
			SignInAnonymous(Save->CachedAnonymousToken, OnComplete);
		}
		else
		{
			OnComplete.ExecuteIfBound(false);
		}
		return;
	}

	// Populate CurrentUser from cached data
	CurrentUser.UserId      = Save->CachedUserId;
	CurrentUser.AccessToken = Save->CachedAccessToken;
	CurrentUser.DisplayName = Save->CachedDisplayName;
	CurrentUser.bIsAnonymous = Save->bIsAnonymous;
	CurrentUser.AnonymousToken = Save->CachedAnonymousToken;

	HttpClient->SetSessionToken(CurrentUser.AccessToken);

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	FOnAuthComplete CapturedOnComplete = OnComplete;
	const FString CachedAnonymousToken = Save->CachedAnonymousToken;

	CheckAuth(FOnAuthComplete::CreateLambda(
		[WeakSelf, CapturedOnComplete, CachedAnonymousToken](bool bSuccess)
		{
			UHorizonAuthManager* Self = WeakSelf.Get();
			if (!Self)
			{
				return;
			}

			if (bSuccess)
			{
				UE_LOG(LogHorizonSDK, Log, TEXT("Session restored for user %s."), *Self->CurrentUser.UserId);
				Self->OnUserSignedIn.Broadcast();
				CapturedOnComplete.ExecuteIfBound(true);
			}
			else
			{
				Self->ClearSession();
				if (!CachedAnonymousToken.IsEmpty())
				{
					Self->SignInAnonymous(CachedAnonymousToken, CapturedOnComplete);
				}
				else
				{
					CapturedOnComplete.ExecuteIfBound(false);
				}
			}
		}
		));
}

void UHorizonAuthManager::QuickSignInAnonymous(const FString& DisplayName, FOnAuthComplete OnComplete)
{
	if (HasCachedAnonymousToken())
	{
		// A failed restore keeps the stored identity. No new guest as a fallback.
		RestoreAnonymousSession(OnComplete);
		return;
	}
	SignUpAnonymous(DisplayName, OnComplete);
}

void UHorizonAuthManager::RestoreSession(FOnAuthComplete OnComplete)
{
	RestoreAnonymousSession(OnComplete);
}

void UHorizonAuthManager::CheckAuth(FOnAuthComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("userId"), CurrentUser.UserId);
	Body->SetStringField(TEXT("sessionToken"), CurrentUser.AccessToken);

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	FOnAuthComplete CapturedOnComplete = OnComplete;

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/check-auth"), false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (!Response.bSuccess)
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("CheckAuth request failed: %s"), *Response.ErrorMessage);
					Self->ClearSession();
					CapturedOnComplete.ExecuteIfBound(false);
					return;
				}

				bool bIsAuthenticated = false;
				if (Response.JsonData.IsValid() && Response.JsonData->HasField(TEXT("isAuthenticated")))
				{
					bIsAuthenticated = Response.JsonData->GetBoolField(TEXT("isAuthenticated"));
				}

				if (bIsAuthenticated)
				{
					CapturedOnComplete.ExecuteIfBound(true);
				}
				else
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("CheckAuth -- Server reports session is not authenticated."));
					Self->ClearSession();
					CapturedOnComplete.ExecuteIfBound(false);
				}
			}
		));
}

// ============================================================
// Link accounts
// ============================================================

void UHorizonAuthManager::LinkEmail(const FString& Email, const FString& Password, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("EMAIL"));
	if (!Email.IsEmpty())
	{
		Body->SetStringField(TEXT("email"), Email);
	}
	if (!Password.IsEmpty())
	{
		Body->SetStringField(TEXT("password"), Password);
	}

	LinkAccount(Body, OnComplete);
}

void UHorizonAuthManager::LinkGoogle(const FString& GoogleAuthCode, const FString& RedirectUri, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("GOOGLE"));
	if (!GoogleAuthCode.IsEmpty())
	{
		Body->SetStringField(TEXT("googleAuthorizationCode"), GoogleAuthCode);
	}
	if (!RedirectUri.IsEmpty())
	{
		Body->SetStringField(TEXT("googleRedirectUri"), RedirectUri);
	}

	LinkAccount(Body, OnComplete);
}

void UHorizonAuthManager::LinkApple(const FString& IdentityToken, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("APPLE"));
	if (!IdentityToken.IsEmpty())
	{
		Body->SetStringField(TEXT("appleIdentityToken"), IdentityToken);
	}

	LinkAccount(Body, OnComplete);
}

void UHorizonAuthManager::LinkSteam(const FString& TicketHex, FOnSteamAuthComplete OnComplete)
{
	if (!FHorizonSteamRules::IsTicketHex(TicketHex))
	{
		OnComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), TEXT("INVALID_REQUEST"), TEXT("Steam ticket must be 1 to 4096 hex characters."));
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("STEAM"));
	Body->SetStringField(TEXT("steamTicket"), TicketHex);

	LinkAccount(Body, FOnRequestComplete(), OnComplete);
}

void UHorizonAuthManager::LinkAccount(TSharedRef<FJsonObject> Body, FOnRequestComplete OnComplete, FOnSteamAuthComplete OnSteamComplete)
{
	// The request type decides transport and merge, never which callback the caller bound.
	FString LinkType;
	Body->TryGetStringField(TEXT("type"), LinkType);
	const bool bSteam = LinkType == TEXT("STEAM");
	if (!CurrentUser.IsValid())
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Link account failed: no signed-in user."));
		OnComplete.ExecuteIfBound(false, TEXT("Not signed in."));
		OnSteamComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), TEXT("SESSION_REQUIRED"), TEXT("Not signed in."));
		return;
	}

	Body->SetStringField(TEXT("userId"), CurrentUser.UserId);
	Body->SetStringField(TEXT("sessionToken"), CurrentUser.AccessToken);
	FString RequestedEmail;
	Body->TryGetStringField(TEXT("email"), RequestedEmail);

	// The link sends its token in the body, so the transport does not guard the session. The response
	// only applies to the user and session that started it.
	const FString InitiatingUserId = CurrentUser.UserId;
	const FString InitiatingToken = CurrentUser.AccessToken;
	const uint64 InitiatingEpoch = HttpClient->GetRequestContextEpoch();

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	FOnRequestComplete CapturedOnComplete = OnComplete;

	const FOnHttpResponse Callback = FOnHttpResponse::CreateLambda(
			[WeakSelf, CapturedOnComplete, OnSteamComplete, bSteam, LinkType, RequestedEmail, InitiatingUserId, InitiatingToken, InitiatingEpoch]
			(const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (Self->CurrentUser.UserId != InitiatingUserId || Self->CurrentUser.AccessToken != InitiatingToken ||
					Self->HttpClient->GetRequestContextEpoch() != InitiatingEpoch)
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("Link account response dropped: the session changed while linking."));
					CapturedOnComplete.ExecuteIfBound(false, TEXT("Session changed while linking."));
					OnSteamComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), TEXT("SESSION_CHANGED"), TEXT("Session changed while linking."));
					return;
				}

				if (!Response.bSuccess || (bSteam && HasFailedAuthStatus(Response)))
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("Link account failed: %s"), *Response.ErrorMessage);
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
					OnSteamComplete.ExecuteIfBound(false, FHorizonSteamAuthResult(), SteamFailureCode(Response), Response.ErrorMessage);
					return;
				}

				// The link response carries no token: the current session token keeps working.
				// The server deleted the guest anonymous token, so drop the local copy too.
				FHorizonUserData& User = Self->CurrentUser;
				const bool bWasGuest = User.bIsAnonymous;
				User.bIsAnonymous = false;
				User.AnonymousToken.Empty();
				const TSharedPtr<FJsonObject>& Json = Response.JsonData;
				FString StringValue;
				bool bFlag = false;

				if (bWasGuest)
				{
					// A guest becomes an account of the linked type.
					User.Email.Empty();
					User.AppleUserId.Empty();
					User.SteamId.Empty();
					User.bIsPrivateRelayEmail = false;
					User.bIsEmailVerified = false;
					if (Json.IsValid())
					{
						if (Json->TryGetStringField(TEXT("email"), StringValue))
						{
							User.Email = StringValue;
						}
						if (Json->TryGetBoolField(TEXT("isVerified"), bFlag))
						{
							User.bIsEmailVerified = bFlag;
						}
						if (Json->TryGetBoolField(TEXT("isPrivateRelayEmail"), bFlag))
						{
							User.bIsPrivateRelayEmail = bFlag;
						}
						if (Json->TryGetStringField(TEXT("appleUserId"), StringValue))
						{
							User.AppleUserId = StringValue;
						}
						if (Json->TryGetStringField(TEXT("steamId"), StringValue))
						{
							User.SteamId = StringValue;
						}
					}

					if (bSteam)
					{
						User.AuthType = EHorizonAuthType::Steam;
					}
					else if (!User.AppleUserId.IsEmpty())
					{
						User.AuthType = EHorizonAuthType::Apple;
					}
					else if (Json.IsValid() && Json->TryGetStringField(TEXT("googleId"), StringValue) && !StringValue.IsEmpty())
					{
						User.AuthType = EHorizonAuthType::Google;
					}
					else
					{
						User.AuthType = EHorizonAuthType::Email;
					}
				}
				else if (LinkType == TEXT("EMAIL"))
				{
					// A non guest keeps its sign in method. Only an email link changes email and verification.
					User.Email = RequestedEmail;
					User.bIsEmailVerified = false;
					User.bIsPrivateRelayEmail = false;
					if (Json.IsValid())
					{
						if (Json->TryGetStringField(TEXT("email"), StringValue) && !StringValue.IsEmpty())
						{
							User.Email = StringValue;
						}
						if (Json->TryGetBoolField(TEXT("isVerified"), bFlag))
						{
							User.bIsEmailVerified = bFlag;
						}
						if (Json->TryGetBoolField(TEXT("isPrivateRelayEmail"), bFlag))
						{
							User.bIsPrivateRelayEmail = bFlag;
						}
					}
				}
				else if (Json.IsValid())
				{
					// Google, Apple or Steam on a non guest: the server keeps the stored email, so email,
					// verification and the Apple relay flag stay. Only the new provider's ID is merged.
					if (LinkType == TEXT("APPLE") && Json->TryGetStringField(TEXT("appleUserId"), StringValue))
					{
						User.AppleUserId = StringValue;
					}
					else if (bSteam && Json->TryGetStringField(TEXT("steamId"), StringValue))
					{
						User.SteamId = StringValue;
					}
				}

				Self->CacheSession();
				UE_LOG(LogHorizonSDK, Log, TEXT("Account linked: %s"), *User.UserId);
				CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				FHorizonSteamAuthResult Result;
				Result.SteamId = User.SteamId;
				OnSteamComplete.ExecuteIfBound(true, Result, TEXT(""), TEXT(""));
			});

	// A Steam ticket is validated once, so a lost Steam request is never resent with the same ticket.
	if (bSteam)
	{
		HttpClient->JsonOnce(Body, TEXT("api/v1/app/user-management/link"), false, false, Callback);
	}
	else
	{
		HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/link"), false, Callback);
	}
}

// ============================================================
// State
// ============================================================

bool UHorizonAuthManager::IsSignedIn() const
{
	return CurrentUser.IsValid();
}

FHorizonUserData UHorizonAuthManager::GetCurrentUser() const
{
	return CurrentUser;
}

void UHorizonAuthManager::SignOut()
{
	ClearSession();
	OnUserSignedOut.Broadcast();
	UE_LOG(LogHorizonSDK, Log, TEXT("User signed out."));
}

// ============================================================
// Account management
// ============================================================

void UHorizonAuthManager::ChangeName(const FString& NewName, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("userId"), CurrentUser.UserId);
	Body->SetStringField(TEXT("sessionToken"), CurrentUser.AccessToken);
	if (!NewName.IsEmpty())
	{
		Body->SetStringField(TEXT("newName"), NewName);
	}

	TWeakObjectPtr<UHorizonAuthManager> WeakSelf(this);
	FOnRequestComplete CapturedOnComplete = OnComplete;

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/change-name"), false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, CapturedOnComplete, NewName](const FHorizonNetworkResponse& Response)
			{
				UHorizonAuthManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (Response.bSuccess)
				{
					Self->CurrentUser.DisplayName = NewName;
					Self->CacheSession();
					CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				}
				else
				{
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
				}
			}
		));
}

void UHorizonAuthManager::ForgotPassword(const FString& Email, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	if (!Email.IsEmpty())
	{
		Body->SetStringField(TEXT("email"), Email);
	}

	FOnRequestComplete CapturedOnComplete = OnComplete;

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/forgot-password"), false,
		FOnHttpResponse::CreateLambda(
			[CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				if (Response.bSuccess)
				{
					CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				}
				else
				{
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
				}
			}
		));
}

void UHorizonAuthManager::VerifyEmail(const FString& Token, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	if (!Token.IsEmpty())
	{
		Body->SetStringField(TEXT("token"), Token);
	}

	FOnRequestComplete CapturedOnComplete = OnComplete;

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/verify-email"), false,
		FOnHttpResponse::CreateLambda(
			[CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				if (Response.bSuccess)
				{
					CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				}
				else
				{
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
				}
			}
		));
}

void UHorizonAuthManager::ResetPassword(const FString& Token, const FString& NewPassword, FOnRequestComplete OnComplete)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	if (!Token.IsEmpty())
	{
		Body->SetStringField(TEXT("token"), Token);
	}
	if (!NewPassword.IsEmpty())
	{
		Body->SetStringField(TEXT("newPassword"), NewPassword);
	}

	FOnRequestComplete CapturedOnComplete = OnComplete;

	HttpClient->PostJson(Body, TEXT("api/v1/app/user-management/reset-password"), false,
		FOnHttpResponse::CreateLambda(
			[CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				if (Response.bSuccess)
				{
					CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				}
				else
				{
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
				}
			}
		));
}

// ============================================================
// Token helpers
// ============================================================

bool UHorizonAuthManager::HasCachedAnonymousToken() const
{
	UHorizonSessionSave* Save = UHorizonSessionSave::LoadFromDisk();
	return Save && !Save->CachedAnonymousToken.IsEmpty();
}

FString UHorizonAuthManager::GetCachedAnonymousToken() const
{
	UHorizonSessionSave* Save = UHorizonSessionSave::LoadFromDisk();
	if (Save)
	{
		return Save->CachedAnonymousToken;
	}
	return FString();
}

// ============================================================
// Internal
// ============================================================

void UHorizonAuthManager::HandleAuthResponse(const FHorizonNetworkResponse& Response, FOnAuthComplete OnComplete)
{
	if (!Response.bSuccess)
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Auth request failed: %s"), *Response.ErrorMessage);
		OnComplete.ExecuteIfBound(false);
		return;
	}

	CurrentUser.UpdateFromAuthResponse(Response.JsonData);
	HttpClient->SetSessionToken(CurrentUser.AccessToken);
	CacheSession();
	OnUserSignedIn.Broadcast();

	UE_LOG(LogHorizonSDK, Log, TEXT("User signed in: %s (%s)"), *CurrentUser.DisplayName, *CurrentUser.UserId);
	OnComplete.ExecuteIfBound(true);
}

void UHorizonAuthManager::CacheSession()
{
	UHorizonSessionSave* Save = NewObject<UHorizonSessionSave>();
	Save->CachedUserId         = CurrentUser.UserId;
	Save->CachedAccessToken    = CurrentUser.AccessToken;
	Save->CachedAnonymousToken = CurrentUser.AnonymousToken;
	Save->CachedDisplayName    = CurrentUser.DisplayName;
	Save->bIsAnonymous         = CurrentUser.bIsAnonymous;

	if (Save->SaveToDisk())
	{
		UE_LOG(LogHorizonSDK, Verbose, TEXT("Session cached to disk."));
	}
	else
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Failed to cache session to disk."));
	}
}

void UHorizonAuthManager::ClearSession()
{
	CurrentUser.Clear();
	if (HttpClient)
	{
		HttpClient->ClearSessionToken();
	}
	// Note: do NOT delete save file here -- keep the anonymous token for future RestoreSession
}
