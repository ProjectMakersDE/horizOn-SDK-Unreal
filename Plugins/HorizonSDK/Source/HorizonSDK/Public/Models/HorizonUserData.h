// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "HorizonTypes.h"
#include "HorizonUserData.generated.h"

class FJsonObject;

USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonUserData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString UserId;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString Email;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString DisplayName;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    EHorizonAuthType AuthType = EHorizonAuthType::Anonymous;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString AccessToken;

    UPROPERTY()
    FString AnonymousToken;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    bool bIsEmailVerified = false;

    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    bool bIsAnonymous = false;

    /** Apple `sub` claim — empty string for non-Apple users. */
    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString AppleUserId;

    /** True if the email is an Apple private relay alias (e.g. ...@privaterelay.appleid.com). */
    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    bool bIsPrivateRelayEmail = false;

    /** 64 bit Steam ID as 17 digit string. Empty when no Steam account is linked or the server did not report it. */
    UPROPERTY(BlueprintReadOnly, Category = "horizOn|User")
    FString SteamId;

    bool IsValid() const { return !UserId.IsEmpty() && !AccessToken.IsEmpty(); }

    void Clear();

    /** Populate from auth response JSON. Field names from server:
     * userId, username, email, accessToken, anonymousToken, authStatus, isAnonymous, isVerified,
     * googleId, appleUserId, isPrivateRelayEmail, steamId */
    void UpdateFromAuthResponse(const TSharedPtr<FJsonObject>& JsonObject);
};
