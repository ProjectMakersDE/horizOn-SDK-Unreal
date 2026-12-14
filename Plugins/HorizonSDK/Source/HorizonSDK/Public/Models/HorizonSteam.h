// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once
#include "CoreMinimal.h"
#include "HorizonSteam.generated.h"
class FJsonObject;

/**
 * Result of SignInSteam and LinkSteam. The SDK never depends on Steamworks: the game requests a
 * Web API ticket with HORIZON_STEAM_TICKET_IDENTITY and passes it in as a hex string.
 */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonSteamAuthResult
{
    GENERATED_BODY()
    /** SignInSteam only: true when this call created the horizOn user. */
    UPROPERTY(BlueprintReadOnly,Category="horizOn|Steam") bool bCreated=false;
    /** Verified 64 bit Steam ID as 17 digit string. Empty on failure. */
    UPROPERTY(BlueprintReadOnly,Category="horizOn|Steam") FString SteamId;
};

/** Local checks the SDK runs before sending a Steam request. */
struct HORIZONSDK_API FHorizonSteamRules
{
    /** Web API ticket as sent by the game: 1 to 4096 hex characters. */
    static bool IsTicketHex(const FString& Value);
    /** 64 bit Steam ID as 17 digit string. */
    static bool IsSteamId(const FString& Value);
    /** Steam achievement API name: 1 to 128 letters, digits or underscores. */
    static bool IsSteamApiName(const FString& Value);
    /** Reads optional newlyUnlockedSteamApiNames of unlock and statistic responses. Absent or null gives an empty list. */
    static bool ReadSteamApiNames(const TSharedPtr<FJsonObject>& Json,TArray<FString>& Out);
};

/**
 * Code on failure: the server authStatus (INVALID_STEAM_TICKET, STEAM_NOT_CONFIGURED, STEAM_NOT_OWNED,
 * STEAM_UNAVAILABLE, USER_NOT_FOUND, PROVIDER_ALREADY_SET, PROVIDER_ALREADY_LINKED, USER_DEACTIVATED, ...),
 * NOT_SUPPORTED on a backend without Steam (simpleServer), or SESSION_REQUIRED, INVALID_REQUEST,
 * RATE_LIMITED, CONNECTION_FAILED. Empty on success.
 */
DECLARE_DELEGATE_FourParams(FOnSteamAuthComplete,bool /*bSuccess*/,const FHorizonSteamAuthResult& /*Result*/,const FString& /*Code*/,const FString& /*Message*/);
