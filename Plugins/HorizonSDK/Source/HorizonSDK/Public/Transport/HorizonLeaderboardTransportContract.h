// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include <cctype>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace HorizonTransportContract
{
	struct FLeaderboardSubmitPlan
	{
		bool bShouldSend = false;
		bool bUseSessionToken = true;
		std::string Endpoint;
		std::string BodyJson;
	};

	inline std::string EscapeJson(const std::string& Value)
	{
		std::ostringstream Result;
		for (const unsigned char Character : Value)
		{
			switch (Character)
			{
			case '\\': Result << "\\\\"; break;
			case '"': Result << "\\\""; break;
			case '\n': Result << "\\n"; break;
			case '\r': Result << "\\r"; break;
			case '\t': Result << "\\t"; break;
			default:
				if (Character < 0x20)
				{
					Result << "\\u" << std::hex << std::setw(4) << std::setfill('0')
						<< static_cast<int>(Character) << std::dec;
				}
				else
				{
					Result << Character;
				}
			}
		}
		return Result.str();
	}

	inline std::string EncodePathSegment(const std::string& Value)
	{
		std::ostringstream Result;
		Result << std::uppercase << std::hex;
		for (const unsigned char Character : Value)
		{
			if (std::isalnum(Character) || Character == '-' || Character == '_' || Character == '.' || Character == '~')
			{
				Result << Character;
			}
			else
			{
				Result << '%' << std::setw(2) << std::setfill('0') << static_cast<int>(Character);
			}
		}
		return Result.str();
	}

	inline std::string Trim(const std::string& Value)
	{
		const std::size_t First = Value.find_first_not_of(" \t\r\n");
		if (First == std::string::npos)
		{
			return {};
		}
		const std::size_t Last = Value.find_last_not_of(" \t\r\n");
		return Value.substr(First, Last - First + 1);
	}

	/**
	 * Builds the score submit request. The body carries userId, score and the
	 * optional leaderboardKey only: the server has no score metadata field
	 * (TASK-881), so the SDK never sends one.
	 */
	inline FLeaderboardSubmitPlan BuildLeaderboardSubmitPlan(
		const std::string& UserId,
		const std::string& SessionToken,
		std::int64_t Score,
		const std::string& BoardKey)
	{
		FLeaderboardSubmitPlan Plan;
		if (UserId.empty() || SessionToken.empty())
		{
			return Plan;
		}

		const std::string NormalizedBoardKey = Trim(BoardKey);
		Plan.bShouldSend = true;
		Plan.Endpoint = NormalizedBoardKey.empty()
			? "/api/v1/app/leaderboard/submit"
			: "/api/v1/app/leaderboards/" + EncodePathSegment(NormalizedBoardKey) + "/submit";
		Plan.BodyJson = "{\"userId\":\"" + EscapeJson(UserId) + "\",\"score\":" + std::to_string(Score);
		if (!NormalizedBoardKey.empty())
		{
			Plan.BodyJson += ",\"leaderboardKey\":\"" + EscapeJson(NormalizedBoardKey) + "\"";
		}
		Plan.BodyJson += "}";
		return Plan;
	}

	// ============================================================
	// TASK-1168: scoring periods and rank rewards
	// ============================================================

	/** Server codes of periods and rewards the SDK surfaces. */
	constexpr const char* LeaderboardCodeNoPreviousPeriod = "NO_PREVIOUS_PERIOD"; // 404 on period=previous
	constexpr const char* LeaderboardCodeNoReward = "NO_REWARD";                  // 404 claim: nothing to claim
	constexpr const char* LeaderboardCodeRewardNotFinal = "REWARD_NOT_FINAL";     // 409 claim: standings not final yet
	constexpr const char* LeaderboardCodeRewardConflict = "REWARD_CONFLICT";      // 409 claim: parallel claim, retry is fine
	constexpr const char* LeaderboardCodePeriodClosed = "PERIOD_CLOSED";          // 409 validated submit: standings final

	/** Local codes (no request is sent). */
	constexpr const char* LeaderboardCodeSessionRequired = "SESSION_REQUIRED";
	constexpr const char* LeaderboardCodeBoardKeyRequired = "BOARD_KEY_REQUIRED";

	struct FLeaderboardRequestPlan
	{
		bool bShouldSend = false;
		bool bUseSessionToken = true;
		std::string Verb = "GET";
		std::string Endpoint;
		std::string BodyJson;
		std::string ErrorCode;
	};

	inline FLeaderboardRequestPlan LeaderboardFailedPlan(const char* ErrorCode)
	{
		FLeaderboardRequestPlan Plan;
		Plan.ErrorCode = ErrorCode;
		return Plan;
	}

	/**
	 * GET top, rank or around. Action is "top", "rank" or "around"; ExtraQuery is the
	 * already formatted "limit=10" / "range=5" or empty. With a board key the V2 path
	 * /leaderboards/{key}/{action} is used; only that path knows periods, so the previous
	 * period without a board key fails locally with BOARD_KEY_REQUIRED. The current period
	 * sends no `period` parameter (the server default).
	 */
	inline FLeaderboardRequestPlan BuildLeaderboardReadPlan(
		const std::string& UserId,
		const std::string& BoardKey,
		const std::string& Action,
		const std::string& ExtraQuery,
		bool bPreviousPeriod)
	{
		if (UserId.empty())
		{
			return LeaderboardFailedPlan(LeaderboardCodeSessionRequired);
		}
		const std::string NormalizedBoardKey = Trim(BoardKey);
		if (NormalizedBoardKey.empty() && bPreviousPeriod)
		{
			return LeaderboardFailedPlan(LeaderboardCodeBoardKeyRequired);
		}

		FLeaderboardRequestPlan Plan;
		Plan.bShouldSend = true;
		Plan.Endpoint = (NormalizedBoardKey.empty()
			? "/api/v1/app/leaderboard/" + Action
			: "/api/v1/app/leaderboards/" + EncodePathSegment(NormalizedBoardKey) + "/" + Action)
			+ "?userId=" + EncodePathSegment(UserId);
		if (!ExtraQuery.empty())
		{
			Plan.Endpoint += "&" + ExtraQuery;
		}
		if (bPreviousPeriod)
		{
			Plan.Endpoint += "&period=previous";
		}
		return Plan;
	}

	/** Shared pre-checks and encoded path for both authenticated reward calls. */
	inline FLeaderboardRequestPlan BuildLeaderboardRewardPlan(
		const std::string& UserId, const std::string& SessionToken, const std::string& BoardKey)
	{
		if (UserId.empty() || SessionToken.empty())
		{
			return LeaderboardFailedPlan(LeaderboardCodeSessionRequired);
		}
		const std::string NormalizedBoardKey = Trim(BoardKey);
		if (NormalizedBoardKey.empty())
		{
			return LeaderboardFailedPlan(LeaderboardCodeBoardKeyRequired);
		}
		FLeaderboardRequestPlan Plan;
		Plan.bShouldSend = true;
		Plan.Endpoint = "/api/v1/app/leaderboards/" + EncodePathSegment(NormalizedBoardKey) + "/reward";
		return Plan;
	}

	/**
	 * GET /leaderboards/{key}/reward?userId= with the player session: the reward of the
	 * previous period. SESSION_REQUIRED without user or session, BOARD_KEY_REQUIRED without key.
	 */
	inline FLeaderboardRequestPlan BuildLeaderboardRewardStatusPlan(
		const std::string& UserId,
		const std::string& SessionToken,
		const std::string& BoardKey,
		bool bCommunity = false)
	{
		FLeaderboardRequestPlan Plan = BuildLeaderboardRewardPlan(UserId, SessionToken, BoardKey);
		if (Plan.bShouldSend)
		{
			Plan.Endpoint += "?userId=" + EncodePathSegment(UserId) + (bCommunity ? "&community=true" : "");
		}
		return Plan;
	}

	/**
	 * POST /leaderboards/{key}/reward/claim with body {"userId":...} and the player session.
	 * The client never sends rank or amounts: the server decides both. A repeat claim is
	 * answered 200 with alreadyClaimed = true and credits nothing, so a resend is safe.
	 */
	inline FLeaderboardRequestPlan BuildLeaderboardRewardClaimPlan(
		const std::string& UserId,
		const std::string& SessionToken,
		const std::string& BoardKey,
		bool bCommunity = false)
	{
		FLeaderboardRequestPlan Plan = BuildLeaderboardRewardPlan(UserId, SessionToken, BoardKey);
		if (!Plan.bShouldSend)
		{
			return Plan;
		}
		Plan.Verb = "POST";
		Plan.Endpoint += bCommunity ? "/claim?community=true" : "/claim";
		Plan.BodyJson = "{\"userId\":\"" + EscapeJson(UserId) + "\"}";
		return Plan;
	}

	/**
	 * True when sending the same claim again may succeed, by the SDK error code of a failed
	 * claim: REWARD_CONFLICT (409, a parallel claim), RATE_LIMITED (429 still answered after the
	 * SDK's own Retry-After retries), CONNECTION_FAILED and SERVER_ERROR. A resend is safe
	 * because a repeat claim credits nothing. Never NO_REWARD or REWARD_NOT_FINAL, which only
	 * change with time, nor local codes.
	 */
	inline bool IsRewardClaimRetryable(const std::string& ErrorCode)
	{
		return ErrorCode == LeaderboardCodeRewardConflict
			|| ErrorCode == "RATE_LIMITED"
			|| ErrorCode == "CONNECTION_FAILED"
			|| ErrorCode == "SERVER_ERROR";
	}

	inline std::vector<std::pair<std::string, std::string>> BuildHeaders(
		const std::string& ProjectKey,
		const std::string& SessionToken,
		bool bUseSessionToken)
	{
		std::vector<std::pair<std::string, std::string>> Headers = {
			{"X-API-Key", ProjectKey}
		};
		if (bUseSessionToken && !SessionToken.empty())
		{
			Headers.emplace_back("Authorization", "Bearer " + SessionToken);
		}
		return Headers;
	}
}
