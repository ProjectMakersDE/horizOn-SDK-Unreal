// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Managers/HorizonLeaderboardManager.h"
#include "HorizonSDKModule.h"
#include "Managers/HorizonPlayerValuesManager.h"
#include "Transport/HorizonLeaderboardTransportContract.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FString NormalizeBoardKey(const FString& BoardKey)
	{
		return BoardKey.TrimStartAndEnd();
	}

	FString BuildLeaderboardCacheKey(const FString& BoardKey, const TCHAR* Action, int32 Value, bool bPreviousPeriod)
	{
		FString NormalizedBoardKey = NormalizeBoardKey(BoardKey);
		if (NormalizedBoardKey.IsEmpty())
		{
			NormalizedBoardKey = TEXT("default");
		}

		return FString::Printf(TEXT("%s:%s:%d%s"), *NormalizedBoardKey, Action, Value,
			bPreviousPeriod ? TEXT(":previous") : TEXT(""));
	}
}

// ============================================================
// Initialization
// ============================================================

void UHorizonLeaderboardManager::Initialize(UHorizonHttpClient* InHttpClient, UHorizonAuthManager* InAuthManager)
{
	HttpClient = InHttpClient;
	AuthManager = InAuthManager;
	UE_LOG(LogHorizonSDK, Log, TEXT("HorizonLeaderboardManager initialized."));
}

void UHorizonLeaderboardManager::SetPlayerValuesManager(UHorizonPlayerValuesManager* InPlayerValuesManager)
{
	PlayerValues = InPlayerValuesManager;
}

// ============================================================
// Submit Score
// ============================================================

void UHorizonLeaderboardManager::SubmitScore(int64 Score, FOnRequestComplete OnComplete, const FString& /*Metadata (deprecated, ignored)*/, const FString& BoardKey)
{
	if (!AuthManager || !HttpClient)
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::SubmitScore -- User is not signed in."));
		LastSubmitErrorCode = TEXT("SESSION_REQUIRED");
		OnComplete.ExecuteIfBound(false, TEXT("User is not signed in."));
		return;
	}

	const FString UserId = AuthManager->GetCurrentUser().UserId;
	const HorizonTransportContract::FLeaderboardSubmitPlan Plan =
		HorizonTransportContract::BuildLeaderboardSubmitPlan(
			TCHAR_TO_UTF8(*UserId),
			TCHAR_TO_UTF8(*HttpClient->GetSessionToken()),
			Score,
			TCHAR_TO_UTF8(*BoardKey));
	if (!Plan.bShouldSend)
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::SubmitScore -- User is not signed in."));
		LastSubmitErrorCode = TEXT("SESSION_REQUIRED");
		OnComplete.ExecuteIfBound(false, TEXT("User is not signed in."));
		return;
	}

	TSharedPtr<FJsonObject> ParsedBody;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Plan.BodyJson.c_str()));
	if (!FJsonSerializer::Deserialize(Reader, ParsedBody) || !ParsedBody.IsValid())
	{
		LastSubmitErrorCode = TEXT("INVALID_REQUEST");
		OnComplete.ExecuteIfBound(false, TEXT("Failed to build leaderboard request."));
		return;
	}

	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);
	FOnRequestComplete CapturedOnComplete = OnComplete;
	const FString Endpoint = UTF8_TO_TCHAR(Plan.Endpoint.c_str());

	HttpClient->PostJson(ParsedBody.ToSharedRef(), Endpoint, Plan.bUseSessionToken,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				UHorizonLeaderboardManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (Response.bSuccess)
				{
					UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::SubmitScore -- Score submitted successfully."));
					Self->LastSubmitErrorCode.Empty();
					Self->ClearCache();
					CapturedOnComplete.ExecuteIfBound(true, TEXT(""));
				}
				else
				{
					// 403 VALIDATED_SUBMIT_REQUIRED: "validated only" board, nothing written, not retried.
					// 403 PLAYER_BANNED: the player is banned from this board, nothing written, not retried.
					Self->LastSubmitErrorCode = Response.GetErrorCodeString();
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::SubmitScore -- Failed (%s): %s"),
						*Self->LastSubmitErrorCode, *Response.ErrorMessage);
					CapturedOnComplete.ExecuteIfBound(false, Response.ErrorMessage);
				}
			}
		));
}

// ============================================================
// Get Top / Rank / Around (TASK-1168: optional scoring period)
// ============================================================

void UHorizonLeaderboardManager::GetTop(int32 Limit, bool bUseCache, FOnLeaderboardEntriesComplete OnComplete, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	GetTopForPeriod(BoardKey, Period, Limit, bUseCache, FOnLeaderboardPeriodEntriesComplete::CreateLambda(
		[OnComplete](bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow&, const FString&)
		{
			OnComplete.ExecuteIfBound(bSuccess, Entries);
		}));
}

void UHorizonLeaderboardManager::GetAround(int32 Range, bool bUseCache, FOnLeaderboardEntriesComplete OnComplete, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	GetAroundForPeriod(BoardKey, Period, Range, bUseCache, FOnLeaderboardPeriodEntriesComplete::CreateLambda(
		[OnComplete](bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow&, const FString&)
		{
			OnComplete.ExecuteIfBound(bSuccess, Entries);
		}));
}

void UHorizonLeaderboardManager::GetRank(bool bUseCache, FOnLeaderboardRankComplete OnComplete, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	GetRankForPeriod(BoardKey, Period, bUseCache, FOnLeaderboardPeriodRankComplete::CreateLambda(
		[OnComplete](bool bSuccess, const FHorizonLeaderboardEntry& Entry, const FHorizonLeaderboardPeriodWindow&, const FString&)
		{
			OnComplete.ExecuteIfBound(bSuccess, Entry);
		}));
}

void UHorizonLeaderboardManager::GetTopForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, int32 Limit, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete)
{
	GetEntriesForPeriod(BoardKey, Period, TEXT("top"), TEXT("limit"), Limit, bUseCache, OnComplete);
}

void UHorizonLeaderboardManager::GetAroundForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, int32 Range, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete)
{
	GetEntriesForPeriod(BoardKey, Period, TEXT("around"), TEXT("range"), Range, bUseCache, OnComplete);
}

void UHorizonLeaderboardManager::GetEntriesForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, const TCHAR* Action,
	const TCHAR* ParamName, int32 ParamValue, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete)
{
	if (!AuthManager || !HttpClient || !AuthManager->IsSignedIn())
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::%s -- User is not signed in."), Action);
		LastErrorCode = TEXT("SESSION_REQUIRED");
		OnComplete.ExecuteIfBound(false, TArray<FHorizonLeaderboardEntry>(), FHorizonLeaderboardPeriodWindow(), LastErrorCode);
		return;
	}

	const bool bPrevious = Period == EHorizonLeaderboardPeriod::Previous;
	const FString CacheKey = BuildLeaderboardCacheKey(BoardKey, Action, ParamValue, bPrevious);

	if (bUseCache)
	{
		const TArray<FHorizonLeaderboardEntry>* Cached = EntriesCache.Find(CacheKey);
		if (Cached)
		{
			UE_LOG(LogHorizonSDK, Verbose, TEXT("Leaderboard::%s -- Returning cached data for key '%s'."), Action, *CacheKey);
			const FHorizonLeaderboardPeriodWindow* CachedPeriod = PeriodCache.Find(CacheKey);
			OnComplete.ExecuteIfBound(true, *Cached, CachedPeriod ? *CachedPeriod : FHorizonLeaderboardPeriodWindow(), FString());
			return;
		}
	}

	const FString UserId = AuthManager->GetCurrentUser().UserId;
	const FString ExtraQuery = FString::Printf(TEXT("%s=%d"), ParamName, ParamValue);
	const HorizonTransportContract::FLeaderboardRequestPlan Plan = HorizonTransportContract::BuildLeaderboardReadPlan(
		TCHAR_TO_UTF8(*UserId), TCHAR_TO_UTF8(*BoardKey), TCHAR_TO_UTF8(Action), TCHAR_TO_UTF8(*ExtraQuery), bPrevious);
	if (!Plan.bShouldSend)
	{
		LastErrorCode = UTF8_TO_TCHAR(Plan.ErrorCode.c_str());
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::%s -- %s"), Action, *LastErrorCode);
		OnComplete.ExecuteIfBound(false, TArray<FHorizonLeaderboardEntry>(), FHorizonLeaderboardPeriodWindow(), LastErrorCode);
		return;
	}

	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);
	const FString ActionName(Action);

	HttpClient->Get(UTF8_TO_TCHAR(Plan.Endpoint.c_str()), true,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete, CacheKey, ActionName](const FHorizonNetworkResponse& Response)
			{
				UHorizonLeaderboardManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (!Response.bSuccess)
				{
					// 404 NO_PREVIOUS_PERIOD: the board has no ended period yet.
					Self->LastErrorCode = Response.GetErrorCodeString();
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::%s -- Failed (%s): %s"), *ActionName, *Self->LastErrorCode, *Response.ErrorMessage);
					OnComplete.ExecuteIfBound(false, TArray<FHorizonLeaderboardEntry>(), FHorizonLeaderboardPeriodWindow(), Self->LastErrorCode);
					return;
				}

				TArray<FHorizonLeaderboardEntry> Entries = ParseEntries(Response.JsonData);
				const FHorizonLeaderboardPeriodWindow Window = FHorizonLeaderboardPeriodWindow::FromField(Response.JsonData, TEXT("period"));
				Self->EntriesCache.Add(CacheKey, Entries);
				Self->PeriodCache.Add(CacheKey, Window);
				Self->LastErrorCode.Empty();

				UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::%s -- Retrieved %d entries."), *ActionName, Entries.Num());
				OnComplete.ExecuteIfBound(true, Entries, Window, FString());
			}
		));
}

void UHorizonLeaderboardManager::GetRankForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, bool bUseCache, FOnLeaderboardPeriodRankComplete OnComplete)
{
	if (!AuthManager || !HttpClient || !AuthManager->IsSignedIn())
	{
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::GetRank -- User is not signed in."));
		LastErrorCode = TEXT("SESSION_REQUIRED");
		OnComplete.ExecuteIfBound(false, FHorizonLeaderboardEntry(), FHorizonLeaderboardPeriodWindow(), LastErrorCode);
		return;
	}

	const bool bPrevious = Period == EHorizonLeaderboardPeriod::Previous;
	const FString CacheKey = BuildLeaderboardCacheKey(BoardKey, TEXT("rank"), 0, bPrevious);

	if (bUseCache)
	{
		const FHorizonLeaderboardEntry* Cached = RankCache.Find(CacheKey);
		if (Cached)
		{
			UE_LOG(LogHorizonSDK, Verbose, TEXT("Leaderboard::GetRank -- Returning cached rank for key '%s'."), *CacheKey);
			const FHorizonLeaderboardPeriodWindow* CachedPeriod = PeriodCache.Find(CacheKey);
			OnComplete.ExecuteIfBound(true, *Cached, CachedPeriod ? *CachedPeriod : FHorizonLeaderboardPeriodWindow(), FString());
			return;
		}
	}

	const FString UserId = AuthManager->GetCurrentUser().UserId;
	const HorizonTransportContract::FLeaderboardRequestPlan Plan = HorizonTransportContract::BuildLeaderboardReadPlan(
		TCHAR_TO_UTF8(*UserId), TCHAR_TO_UTF8(*BoardKey), "rank", "", bPrevious);
	if (!Plan.bShouldSend)
	{
		LastErrorCode = UTF8_TO_TCHAR(Plan.ErrorCode.c_str());
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::GetRank -- %s"), *LastErrorCode);
		OnComplete.ExecuteIfBound(false, FHorizonLeaderboardEntry(), FHorizonLeaderboardPeriodWindow(), LastErrorCode);
		return;
	}

	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);

	HttpClient->Get(UTF8_TO_TCHAR(Plan.Endpoint.c_str()), true,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete, CacheKey](const FHorizonNetworkResponse& Response)
			{
				UHorizonLeaderboardManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				if (!Response.bSuccess)
				{
					Self->LastErrorCode = Response.GetErrorCodeString();
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::GetRank -- Failed (%s): %s"), *Self->LastErrorCode, *Response.ErrorMessage);
					OnComplete.ExecuteIfBound(false, FHorizonLeaderboardEntry(), FHorizonLeaderboardPeriodWindow(), Self->LastErrorCode);
					return;
				}

				FHorizonLeaderboardEntry Entry = FHorizonLeaderboardEntry::FromJson(Response.JsonData);
				const FHorizonLeaderboardPeriodWindow Window = FHorizonLeaderboardPeriodWindow::FromField(Response.JsonData, TEXT("period"));
				Self->RankCache.Add(CacheKey, Entry);
				Self->PeriodCache.Add(CacheKey, Window);
				Self->LastErrorCode.Empty();

				UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::GetRank -- Position: %d, Score: %lld"), Entry.Position, Entry.Score);
				OnComplete.ExecuteIfBound(true, Entry, Window, FString());
			}
		));
}

// ============================================================
// Rewards of the previous period (TASK-1168)
// ============================================================

void UHorizonLeaderboardManager::GetReward(const FString& BoardKey, FOnLeaderboardRewardComplete OnComplete, bool bCommunity)
{
	const FString UserId = AuthManager ? AuthManager->GetCurrentUser().UserId : FString();
	const FString SessionToken = HttpClient ? HttpClient->GetSessionToken() : FString();
	const HorizonTransportContract::FLeaderboardRequestPlan Plan = HorizonTransportContract::BuildLeaderboardRewardStatusPlan(
		TCHAR_TO_UTF8(*UserId), TCHAR_TO_UTF8(*SessionToken), TCHAR_TO_UTF8(*BoardKey), bCommunity);
	if (!HttpClient || !Plan.bShouldSend)
	{
		LastErrorCode = Plan.ErrorCode.empty() ? FString(TEXT("SESSION_REQUIRED")) : FString(UTF8_TO_TCHAR(Plan.ErrorCode.c_str()));
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::GetReward -- %s"), *LastErrorCode);
		OnComplete.ExecuteIfBound(false, FHorizonLeaderboardRewardStatus(), LastErrorCode, LastErrorCode);
		return;
	}

	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);
	HttpClient->Get(UTF8_TO_TCHAR(Plan.Endpoint.c_str()), Plan.bUseSessionToken,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete](const FHorizonNetworkResponse& Response)
			{
				UHorizonLeaderboardManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				FHorizonLeaderboardRewardStatus Reward;
				if (!Response.bSuccess)
				{
					Self->LastErrorCode = Response.GetErrorCodeString();
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::GetReward -- Failed (%s): %s"), *Self->LastErrorCode, *Response.ErrorMessage);
					OnComplete.ExecuteIfBound(false, Reward, Self->LastErrorCode, Response.ErrorMessage);
					return;
				}
				if (!FHorizonLeaderboardRewardStatus::TryFromJson(Response.JsonData, Reward))
				{
					Self->LastErrorCode = TEXT("INVALID_RESPONSE");
					OnComplete.ExecuteIfBound(false, FHorizonLeaderboardRewardStatus(), Self->LastErrorCode, TEXT("Reward status without status."));
					return;
				}

				Self->LastErrorCode.Empty();
				UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::GetReward -- %s (rank %lld)."), *Reward.StatusName, Reward.Rank);
				OnComplete.ExecuteIfBound(true, Reward, FString(), FString());
			}
		));
}

void UHorizonLeaderboardManager::ClaimReward(const FString& BoardKey, FOnLeaderboardRewardClaimComplete OnComplete, bool bCommunity)
{
	const FString UserId = AuthManager ? AuthManager->GetCurrentUser().UserId : FString();
	const FString SessionToken = HttpClient ? HttpClient->GetSessionToken() : FString();
	const HorizonTransportContract::FLeaderboardRequestPlan Plan = HorizonTransportContract::BuildLeaderboardRewardClaimPlan(
		TCHAR_TO_UTF8(*UserId), TCHAR_TO_UTF8(*SessionToken), TCHAR_TO_UTF8(*BoardKey), bCommunity);
	if (!HttpClient || !Plan.bShouldSend)
	{
		LastErrorCode = Plan.ErrorCode.empty() ? FString(TEXT("SESSION_REQUIRED")) : FString(UTF8_TO_TCHAR(Plan.ErrorCode.c_str()));
		UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::ClaimReward -- %s"), *LastErrorCode);
		OnComplete.ExecuteIfBound(false, FHorizonLeaderboardRewardClaim(), LastErrorCode, LastErrorCode);
		return;
	}

	TSharedPtr<FJsonObject> Body;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Plan.BodyJson.c_str()));
	if (!FJsonSerializer::Deserialize(Reader, Body) || !Body.IsValid())
	{
		LastErrorCode = TEXT("INVALID_REQUEST");
		OnComplete.ExecuteIfBound(false, FHorizonLeaderboardRewardClaim(), LastErrorCode, TEXT("Failed to build the claim request."));
		return;
	}

	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);
	HttpClient->PostJson(Body.ToSharedRef(), UTF8_TO_TCHAR(Plan.Endpoint.c_str()), Plan.bUseSessionToken,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, OnComplete, UserId](const FHorizonNetworkResponse& Response)
			{
				UHorizonLeaderboardManager* Self = WeakSelf.Get();
				if (!Self)
				{
					return;
				}

				FHorizonLeaderboardRewardClaim Claim;
				if (!Response.bSuccess)
				{
					// 404 NO_REWARD, 409 REWARD_NOT_FINAL, 409 REWARD_CONFLICT (retry is fine),
					// RATE_LIMITED once the HTTP client's Retry-After retries are used up.
					Self->LastErrorCode = Response.GetErrorCodeString();
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::ClaimReward -- Failed (%s): %s"), *Self->LastErrorCode, *Response.ErrorMessage);
					OnComplete.ExecuteIfBound(false, Claim, Self->LastErrorCode, Response.ErrorMessage);
					return;
				}

				const TSharedPtr<FJsonObject>* ValuesObject = nullptr;
				if (!FHorizonLeaderboardRewardStatus::TryFromClaimJson(Response.JsonData, Claim.Reward, Claim.bAlreadyClaimed)
					|| !Response.JsonData->TryGetObjectField(TEXT("playerValues"), ValuesObject) || !ValuesObject
					|| !FHorizonPlayerValuesState::TryFromJson(*ValuesObject, Claim.PlayerValues))
				{
					// The claim may have been credited: sending it again is safe (alreadyClaimed).
					Self->LastErrorCode = TEXT("INVALID_RESPONSE");
					OnComplete.ExecuteIfBound(false, FHorizonLeaderboardRewardClaim(), Self->LastErrorCode, TEXT("Invalid claim response."));
					return;
				}

				// Adopt the authoritative balances like an Inbox claim. A refused snapshot (other
				// player signed in meanwhile, older revision) leaves the cache; the claim stands and
				// bPlayerValuesApplied tells the game to reload its player values.
				Claim.bPlayerValuesApplied = Self->PlayerValues && Self->PlayerValues->AcceptServerState(UserId, Claim.PlayerValues);
				if (!Claim.bPlayerValuesApplied)
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::ClaimReward -- Reward claimed, but the local player values were not updated (reload them)."));
				}

				Self->LastErrorCode.Empty();
				UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::ClaimReward -- %s (rank %lld)."),
					Claim.bAlreadyClaimed ? TEXT("Already claimed") : TEXT("Claimed"), Claim.Reward.Rank);
				OnComplete.ExecuteIfBound(true, Claim, FString(), FString());
			}
		));
}

bool UHorizonLeaderboardManager::IsRewardClaimRetryable(const FString& ErrorCode)
{
	return HorizonTransportContract::IsRewardClaimRetryable(TCHAR_TO_UTF8(*ErrorCode));
}

// ============================================================
// List Boards
// ============================================================

void UHorizonLeaderboardManager::ListBoards(FOnLeaderboardBoardsComplete OnComplete)
{
	TWeakObjectPtr<UHorizonLeaderboardManager> WeakSelf(this);
	FOnLeaderboardBoardsComplete CapturedOnComplete = OnComplete;

	HttpClient->Get(TEXT("api/v1/app/leaderboards"), false,
		FOnHttpResponse::CreateLambda(
			[WeakSelf, CapturedOnComplete](const FHorizonNetworkResponse& Response)
			{
				if (!WeakSelf.IsValid())
				{
					return;
				}

				if (!Response.bSuccess)
				{
					UE_LOG(LogHorizonSDK, Warning, TEXT("Leaderboard::ListBoards -- Failed: %s"), *Response.ErrorMessage);
					CapturedOnComplete.ExecuteIfBound(false, TArray<FHorizonLeaderboardBoard>());
					return;
				}

				TArray<FHorizonLeaderboardBoard> Boards;
				if (Response.JsonData.IsValid())
				{
					const TArray<TSharedPtr<FJsonValue>>* BoardsArray;
					if (Response.JsonData->TryGetArrayField(TEXT("boards"), BoardsArray))
					{
						for (const TSharedPtr<FJsonValue>& Value : *BoardsArray)
						{
							if (Value.IsValid() && Value->Type == EJson::Object)
							{
								Boards.Add(FHorizonLeaderboardBoard::FromJson(Value->AsObject()));
							}
						}
					}
				}

				UE_LOG(LogHorizonSDK, Log, TEXT("Leaderboard::ListBoards -- Retrieved %d boards."), Boards.Num());
				CapturedOnComplete.ExecuteIfBound(true, Boards);
			}
		));
}

// ============================================================
// Cache
// ============================================================

void UHorizonLeaderboardManager::ClearCache()
{
	EntriesCache.Empty();
	RankCache.Empty();
	PeriodCache.Empty();
	UE_LOG(LogHorizonSDK, Verbose, TEXT("Leaderboard cache cleared."));
}

// ============================================================
// Helpers
// ============================================================

TArray<FHorizonLeaderboardEntry> UHorizonLeaderboardManager::ParseEntries(const TSharedPtr<FJsonObject>& JsonData)
{
	TArray<FHorizonLeaderboardEntry> Entries;
	if (!JsonData.IsValid())
	{
		return Entries;
	}

	const TArray<TSharedPtr<FJsonValue>>* EntriesArray;
	if (JsonData->TryGetArrayField(TEXT("entries"), EntriesArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *EntriesArray)
		{
			if (Value.IsValid() && Value->Type == EJson::Object)
			{
				Entries.Add(FHorizonLeaderboardEntry::FromJson(Value->AsObject()));
			}
		}
	}

	return Entries;
}
