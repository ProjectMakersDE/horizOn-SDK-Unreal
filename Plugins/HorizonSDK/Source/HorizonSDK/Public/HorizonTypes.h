// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "HorizonTypes.generated.h"

// ============================================================
// horizOn SDK - Shared Types
// ============================================================

/**
 * Identity string for Steam Web API tickets sent to horizOn. Pass it to
 * ISteamUser::GetAuthTicketForWebApi and request a fresh ticket for every
 * SignInSteam and LinkSteam call. Narrow string literal, usable with steam_api directly.
 */
#define HORIZON_STEAM_TICKET_IDENTITY "horizon"

// --- Enums ---

UENUM(BlueprintType)
enum class EHorizonAuthType : uint8
{
    Anonymous UMETA(DisplayName = "Anonymous"),
    Email UMETA(DisplayName = "Email"),
    Google UMETA(DisplayName = "Google"),
    Apple UMETA(DisplayName = "Apple"),
    Steam UMETA(DisplayName = "Steam")
};

UENUM(BlueprintType)
enum class EHorizonConnectionStatus : uint8
{
    Disconnected,
    Connecting,
    Connected,
    Failed
};

UENUM(BlueprintType)
enum class EHorizonLogLevel : uint8
{
    Debug,
    Info,
    Warning,
    Error,
    None
};

UENUM(BlueprintType)
enum class EHorizonErrorCode : uint8
{
    None = 0,
    InvalidRequest,
    Unauthorized,
    Forbidden,
    NotFound,
    Conflict,
    RateLimited,
    ServerError,
    ConnectionFailed,
    Unknown
};

UENUM(BlueprintType)
enum class EHorizonCrashType : uint8
{
    Crash       UMETA(DisplayName = "Crash"),
    NonFatal    UMETA(DisplayName = "Non-Fatal"),
    Anr         UMETA(DisplayName = "ANR")
};

// --- Dynamic Multicast Delegates (Blueprint-bindable events) ---

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorizonConnected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHorizonConnectionFailed, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorizonUserSignedIn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorizonUserSignedOut);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHorizonOutputUpdated, const FString&, OutputText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHorizonCrashReported, const FString&, ReportId, const FString&, GroupId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHorizonCrashReportFailed, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorizonCrashSessionRegistered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHorizonBreadcrumbRecorded, const FString&, Message);

// --- C++ Delegates (non-Blueprint, for manager callbacks) ---

DECLARE_DELEGATE_OneParam(FOnAuthComplete, bool /*bSuccess*/);
DECLARE_DELEGATE_TwoParams(FOnRequestComplete, bool /*bSuccess*/, const FString& /*ErrorMessage*/);
DECLARE_DELEGATE_TwoParams(FOnStringComplete, bool /*bSuccess*/, const FString& /*Data*/);
DECLARE_DELEGATE_TwoParams(FOnBinaryComplete, bool /*bSuccess*/, const TArray<uint8>& /*Data*/);
DECLARE_DELEGATE_ThreeParams(FOnCrashReportComplete, bool /*bSuccess*/, const FString& /*ReportId*/, const FString& /*GroupId*/);
DECLARE_DELEGATE_OneParam(FOnCrashSessionComplete, bool /*bSuccess*/);
