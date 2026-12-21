// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "HorizonTypes.h"
#include "Http/HorizonHttpClient.h"
#include "Managers/HorizonAuthManager.h"
#include "Models/HorizonLeaderboardBoard.h"
#include "Models/HorizonLeaderboardEntry.h"
#include "Models/HorizonLeaderboardPeriod.h"
#include "Models/HorizonLeaderboardRewardClaim.h"
#include "HorizonLeaderboardManager.generated.h"

DECLARE_DELEGATE_TwoParams(FOnLeaderboardEntriesComplete, bool /*bSuccess*/, const TArray<FHorizonLeaderboardEntry>& /*Entries*/);
DECLARE_DELEGATE_TwoParams(FOnLeaderboardRankComplete, bool /*bSuccess*/, const FHorizonLeaderboardEntry& /*Entry*/);
DECLARE_DELEGATE_TwoParams(FOnLeaderboardBoardsComplete, bool /*bSuccess*/, const TArray<FHorizonLeaderboardBoard>& /*Boards*/);

/**
 * Period-aware reads (TASK-1168). Period is the `period` window of the response
 * (bPresent false for boards that never had a schedule). On failure ErrorCode is the server
 * `code` ("NO_PREVIOUS_PERIOD" for the previous period of a board without one), a local code
 * ("SESSION_REQUIRED", "BOARD_KEY_REQUIRED") or the SDK's HTTP mapping.
 */
DECLARE_DELEGATE_FourParams(FOnLeaderboardPeriodEntriesComplete, bool /*bSuccess*/, const TArray<FHorizonLeaderboardEntry>& /*Entries*/, const FHorizonLeaderboardPeriodWindow& /*Period*/, const FString& /*ErrorCode*/);
DECLARE_DELEGATE_FourParams(FOnLeaderboardPeriodRankComplete, bool /*bSuccess*/, const FHorizonLeaderboardEntry& /*Entry*/, const FHorizonLeaderboardPeriodWindow& /*Period*/, const FString& /*ErrorCode*/);

/** Reward of the previous period. On failure ErrorCode is the server `code`, a local code or the HTTP mapping. */
DECLARE_DELEGATE_FourParams(FOnLeaderboardRewardComplete, bool /*bSuccess*/, const FHorizonLeaderboardRewardStatus& /*Reward*/, const FString& /*ErrorCode*/, const FString& /*ErrorMessage*/);

/**
 * Reward claim. On failure ErrorCode is "NO_REWARD" (404), "REWARD_NOT_FINAL" (409),
 * "REWARD_CONFLICT" (409, retry is fine), "RATE_LIMITED" (429 after the SDK's Retry-After
 * retries), a local code or the HTTP mapping. See IsRewardClaimRetryable.
 */
DECLARE_DELEGATE_FourParams(FOnLeaderboardRewardClaimComplete, bool /*bSuccess*/, const FHorizonLeaderboardRewardClaim& /*Claim*/, const FString& /*ErrorCode*/, const FString& /*ErrorMessage*/);

class UHorizonPlayerValuesManager;

/**
 * Leaderboard Manager for the horizOn SDK.
 *
 * Supports submitting scores, retrieving top entries, player rank,
 * and surrounding entries with in-memory caching.
 */
UCLASS(BlueprintType)
class HORIZONSDK_API UHorizonLeaderboardManager : public UObject
{
	GENERATED_BODY()

public:
	/** Initialize with HTTP client and auth manager references. */
	void Initialize(UHorizonHttpClient* InHttpClient, UHorizonAuthManager* InAuthManager);

	/** A successful ClaimReward adopts the returned balances into this manager's state. */
	void SetPlayerValuesManager(UHorizonPlayerValuesManager* InPlayerValuesManager);

	/**
	 * Submit a score for the current signed-in user.
	 * Clears the leaderboard cache on success.
	 * @param Score      The score to submit.
	 * @param OnComplete Called with (bSuccess, ErrorMessage).
	 * @param Metadata   Deprecated and ignored: the server has no score metadata, the SDK
	 *                   never sends it. Kept for source compatibility; the parameter is
	 *                   removed in the next major version. Store per-player data in the
	 *                   player profile or Cloud Save instead.
	 * @param BoardKey   Optional board key for multi-board leaderboards.
	 */
	void SubmitScore(int64 Score, FOnRequestComplete OnComplete, const FString& Metadata = TEXT(""), const FString& BoardKey = TEXT(""));

	/**
	 * Get the top N leaderboard entries.
	 * @param Limit      Maximum number of entries to retrieve.
	 * @param bUseCache  If true, return cached data when available.
	 * @param OnComplete Called with (bSuccess, Entries).
	 * @param BoardKey   Optional board key for multi-board leaderboards.
	 * @param Period     Scoring period (TASK-1168); Previous needs a BoardKey. Use
	 *                   GetTopForPeriod to also receive the period window and error code.
	 */
	void GetTop(int32 Limit, bool bUseCache, FOnLeaderboardEntriesComplete OnComplete, const FString& BoardKey = TEXT(""),
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	/**
	 * Get the rank entry for the current signed-in user.
	 * @param bUseCache  If true, return cached data when available.
	 * @param OnComplete Called with (bSuccess, Entry).
	 * @param BoardKey   Optional board key for multi-board leaderboards.
	 * @param Period     Scoring period (TASK-1168); Previous needs a BoardKey.
	 */
	void GetRank(bool bUseCache, FOnLeaderboardRankComplete OnComplete, const FString& BoardKey = TEXT(""),
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	/**
	 * Get leaderboard entries around the current user.
	 * @param Range      Number of entries above and below.
	 * @param bUseCache  If true, return cached data when available.
	 * @param OnComplete Called with (bSuccess, Entries).
	 * @param BoardKey   Optional board key for multi-board leaderboards.
	 * @param Period     Scoring period (TASK-1168); Previous needs a BoardKey.
	 */
	void GetAround(int32 Range, bool bUseCache, FOnLeaderboardEntriesComplete OnComplete, const FString& BoardKey = TEXT(""),
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	/**
	 * Top N of a board in the given scoring period (TASK-1168), with the period window of the
	 * response. Current sends no `period` parameter; Previous answers 404 NO_PREVIOUS_PERIOD when
	 * the board has no ended period. Boards with a period use shared ranks (1, 1, 3).
	 */
	void GetTopForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, int32 Limit, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete);

	/** Rank of the signed-in player in the given scoring period (TASK-1168). */
	void GetRankForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, bool bUseCache, FOnLeaderboardPeriodRankComplete OnComplete);

	/** Entries around the signed-in player in the given scoring period (TASK-1168). */
	void GetAroundForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, int32 Range, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete);

	/**
	 * Reward of the previous period for the signed-in player (TASK-1168): NONE, PENDING
	 * (FinalAt), AVAILABLE (ClaimableUntil) or CLAIMED (ClaimedAt). Needs the player session. Set bCommunity for the separate contributor bonus.
	 */
	void GetReward(const FString& BoardKey, FOnLeaderboardRewardComplete OnComplete, bool bCommunity = false);

	/**
	 * Claims the previous rank reward or, with bCommunity, the separate contributor bonus. Sends only the user id: the server
	 * decides rank and amounts. A repeat claim succeeds with bAlreadyClaimed = true and credits
	 * nothing, so resending after an unclear result is safe. The returned balances are adopted
	 * by the PlayerValues manager. Unclaimed rewards expire when the following period ends.
	 */
	void ClaimReward(const FString& BoardKey, FOnLeaderboardRewardClaimComplete OnComplete, bool bCommunity = false);

	/**
	 * True when a failed ClaimReward may succeed if sent again: REWARD_CONFLICT, RATE_LIMITED,
	 * CONNECTION_FAILED and SERVER_ERROR. False for NO_REWARD, REWARD_NOT_FINAL and local codes.
	 */
	UFUNCTION(BlueprintPure, Category = "horizOn|Leaderboard")
	static bool IsRewardClaimRetryable(const FString& ErrorCode);

	/**
	 * List available leaderboard boards for this app.
	 * @param OnComplete Called with (bSuccess, Boards).
	 */
	void ListBoards(FOnLeaderboardBoardsComplete OnComplete);

	/** Clear all cached leaderboard data. */
	UFUNCTION(BlueprintCallable, Category = "horizOn|Leaderboard")
	void ClearCache();

	/**
	 * Error code of the last failed SubmitScore, empty after a success (the OnComplete
	 * signature is unchanged). "VALIDATED_SUBMIT_REQUIRED" means the board accepts
	 * validated runs only (FHorizonLeaderboardBoard::bValidatedOnly): nothing was written,
	 * the SDK does not retry, submit through ValidatedActions->SubmitValidated instead.
	 * "PLAYER_BANNED" (403) means the player is banned from this board: nothing was written,
	 * the SDK does not retry. Otherwise the server `code`, "SESSION_REQUIRED" or the HTTP mapping.
	 */
	UFUNCTION(BlueprintPure, Category = "horizOn|Leaderboard")
	FString GetLastSubmitErrorCode() const { return LastSubmitErrorCode; }

	/** Error code of the last failed read, GetReward or ClaimReward; empty after a success. */
	UFUNCTION(BlueprintPure, Category = "horizOn|Leaderboard")
	FString GetLastErrorCode() const { return LastErrorCode; }

private:
	UPROPERTY()
	UHorizonHttpClient* HttpClient;

	UPROPERTY()
	UHorizonPlayerValuesManager* PlayerValues = nullptr;

	UPROPERTY()
	UHorizonAuthManager* AuthManager;

	/** Cache for entries, keyed by board/action/range. */
	TMap<FString, TArray<FHorizonLeaderboardEntry>> EntriesCache;

	/** Cache for the current user's rank, keyed by board. */
	TMap<FString, FHorizonLeaderboardEntry> RankCache;

	/** Period window of each cached response, same keys as the two caches above. */
	TMap<FString, FHorizonLeaderboardPeriodWindow> PeriodCache;

	/** See GetLastErrorCode(). */
	FString LastErrorCode;

	/** See GetLastSubmitErrorCode(). */
	FString LastSubmitErrorCode;

	/** Parse an array of leaderboard entries from a JSON "entries" field. */
	static TArray<FHorizonLeaderboardEntry> ParseEntries(const TSharedPtr<FJsonObject>& JsonData);

	/** Shared GET of top and around. */
	void GetEntriesForPeriod(const FString& BoardKey, EHorizonLeaderboardPeriod Period, const TCHAR* Action,
		const TCHAR* ParamName, int32 ParamValue, bool bUseCache, FOnLeaderboardPeriodEntriesComplete OnComplete);
};
