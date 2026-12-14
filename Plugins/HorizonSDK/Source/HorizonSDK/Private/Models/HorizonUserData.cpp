// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Models/HorizonUserData.h"
#include "Dom/JsonObject.h"

void FHorizonUserData::Clear()
{
    UserId.Empty();
    Email.Empty();
    DisplayName.Empty();
    AuthType = EHorizonAuthType::Anonymous;
    AccessToken.Empty();
    AnonymousToken.Empty();
    bIsEmailVerified = false;
    bIsAnonymous = false;
    AppleUserId.Empty();
    bIsPrivateRelayEmail = false;
    SteamId.Empty();
}

void FHorizonUserData::UpdateFromAuthResponse(const TSharedPtr<FJsonObject>& JsonObject)
{
    if (!JsonObject.IsValid()) return;

    UserId = JsonObject->GetStringField(TEXT("userId"));
    DisplayName = JsonObject->GetStringField(TEXT("username"));
    Email.Empty();
    JsonObject->TryGetStringField(TEXT("email"), Email);
    AccessToken.Empty();
    JsonObject->TryGetStringField(TEXT("accessToken"), AccessToken);
    bIsAnonymous = JsonObject->GetBoolField(TEXT("isAnonymous"));
    bIsEmailVerified = JsonObject->GetBoolField(TEXT("isVerified"));

    // AnonymousToken may not be present in all responses
    if (JsonObject->HasField(TEXT("anonymousToken")))
    {
        AnonymousToken = JsonObject->GetStringField(TEXT("anonymousToken"));
    }

    // Apple-specific fields (non-breaking — default to empty/false for non-Apple users)
    // Sign in responses send null for missing providers, TryGetStringField leaves the value empty then.
    AppleUserId.Empty();
    JsonObject->TryGetStringField(TEXT("appleUserId"), AppleUserId);

    if (JsonObject->HasField(TEXT("isPrivateRelayEmail")))
    {
        bIsPrivateRelayEmail = JsonObject->GetBoolField(TEXT("isPrivateRelayEmail"));
    }
    else
    {
        bIsPrivateRelayEmail = false;
    }

    SteamId.Empty();
    JsonObject->TryGetStringField(TEXT("steamId"), SteamId);

    // Determine auth type from response
    if (bIsAnonymous)
    {
        AuthType = EHorizonAuthType::Anonymous;
    }
    else if (!AppleUserId.IsEmpty())
    {
        AuthType = EHorizonAuthType::Apple;
    }
    else if (FString GoogleId; JsonObject->TryGetStringField(TEXT("googleId"), GoogleId) && !GoogleId.IsEmpty())
    {
        AuthType = EHorizonAuthType::Google;
    }
    else if (!SteamId.IsEmpty())
    {
        AuthType = EHorizonAuthType::Steam;
    }
    else
    {
        AuthType = EHorizonAuthType::Email;
    }
}
