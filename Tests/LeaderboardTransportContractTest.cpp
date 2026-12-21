#include "Transport/HorizonLeaderboardTransportContract.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
	constexpr int Port = 18723;

	void Require(bool Condition, const char* Message)
	{
		if (!Condition)
		{
			throw std::runtime_error(Message);
		}
	}

	std::string ReceiveRequest(int Socket)
	{
		std::string Request;
		char Buffer[4096];
		for (;;)
		{
			const ssize_t Read = recv(Socket, Buffer, sizeof(Buffer), 0);
			if (Read <= 0)
			{
				break;
			}
			Request.append(Buffer, static_cast<std::size_t>(Read));
			const std::size_t HeaderEnd = Request.find("\r\n\r\n");
			if (HeaderEnd != std::string::npos)
			{
				const std::size_t LengthHeader = Request.find("Content-Length: ");
				if (LengthHeader != std::string::npos)
				{
					const std::size_t LengthStart = LengthHeader + std::strlen("Content-Length: ");
					const std::size_t LengthEnd = Request.find("\r\n", LengthStart);
					const std::size_t BodyLength = std::stoul(Request.substr(LengthStart, LengthEnd - LengthStart));
					if (Request.size() >= HeaderEnd + 4 + BodyLength)
					{
						break;
					}
				}
				else
				{
					break; // A GET carries no body.
				}
			}
		}
		return Request;
	}
}

namespace
{
	using namespace HorizonTransportContract;

	/** One request the loopback server expects and the canned answer it sends. */
	struct FExchange
	{
		std::string RequestLine;
		std::vector<std::string> Contains;
		std::vector<std::string> Absent;
		std::string Response;
	};

	std::string HttpResponse(const std::string& Status, const std::string& Body)
	{
		return "HTTP/1.1 " + Status + "\r\nContent-Length: " + std::to_string(Body.size()) +
			"\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n" + Body;
	}

	std::string BuildRawRequest(const FLeaderboardRequestPlan& Plan)
	{
		std::string Request = Plan.Verb + " " + Plan.Endpoint + " HTTP/1.1\r\nHost: 127.0.0.1\r\n";
		for (const auto& Header : BuildHeaders("project-key-720", "session-token-720", Plan.bUseSessionToken))
		{
			Request += Header.first + ": " + Header.second + "\r\n";
		}
		if (!Plan.BodyJson.empty())
		{
			Request += "Content-Type: application/json\r\nContent-Length: " + std::to_string(Plan.BodyJson.size()) + "\r\n";
		}
		return Request + "Connection: close\r\n\r\n" + Plan.BodyJson;
	}

	std::string Exchange(const std::string& RawRequest)
	{
		const int ClientSocket = socket(AF_INET, SOCK_STREAM, 0);
		Require(ClientSocket >= 0, "could not create client socket");
		sockaddr_in Address{};
		Address.sin_family = AF_INET;
		Address.sin_port = htons(Port);
		inet_pton(AF_INET, "127.0.0.1", &Address.sin_addr);
		Require(connect(ClientSocket, reinterpret_cast<sockaddr*>(&Address), sizeof(Address)) == 0, "connect failed");
		send(ClientSocket, RawRequest.data(), RawRequest.size(), 0);
		std::string Response;
		char Buffer[4096];
		for (;;)
		{
			const ssize_t Read = recv(ClientSocket, Buffer, sizeof(Buffer), 0);
			if (Read <= 0)
			{
				break;
			}
			Response.append(Buffer, static_cast<std::size_t>(Read));
		}
		close(ClientSocket);
		return Response;
	}
}

int main()
{
	using namespace HorizonTransportContract;
	const FLeaderboardSubmitPlan Plan = BuildLeaderboardSubmitPlan(
		"user-720", "session-token-720", 4242, "season one");
	Require(Plan.bShouldSend, "signed user did not produce a submit plan");
	Require(Plan.BodyJson == "{\"userId\":\"user-720\",\"score\":4242,\"leaderboardKey\":\"season one\"}",
		"incorrect submit body");
	// TASK-881: the server has no score metadata, the SDK never sends it.
	Require(Plan.BodyJson.find("metadata") == std::string::npos, "submit body must not contain metadata");
	Require(!BuildLeaderboardSubmitPlan("", "session-token-720", 99, "season one").bShouldSend,
		"missing user id did not block submit");
	Require(!BuildLeaderboardSubmitPlan("user-720", "", 99, "season one").bShouldSend,
		"missing session token did not block submit");

	// ---- TASK-1168: period query parameter --------------------------------------------------
	const FLeaderboardRequestPlan CurrentTop = BuildLeaderboardReadPlan("user-720", "weekly", "top", "limit=10", false);
	Require(CurrentTop.bShouldSend && CurrentTop.Verb == "GET", "current top must be sent as GET");
	Require(CurrentTop.Endpoint == "/api/v1/app/leaderboards/weekly/top?userId=user-720&limit=10",
		"current period must send no period parameter");
	Require(BuildLeaderboardReadPlan("user-720", "weekly", "top", "limit=10", true).Endpoint ==
		"/api/v1/app/leaderboards/weekly/top?userId=user-720&limit=10&period=previous", "previous top endpoint");
	Require(BuildLeaderboardReadPlan("user-720", " weekly ", "rank", "", true).Endpoint ==
		"/api/v1/app/leaderboards/weekly/rank?userId=user-720&period=previous", "previous rank endpoint");
	Require(BuildLeaderboardReadPlan("user-720", "weekly", "around", "range=5", true).Endpoint ==
		"/api/v1/app/leaderboards/weekly/around?userId=user-720&range=5&period=previous", "previous around endpoint");
	Require(BuildLeaderboardReadPlan("user-720", "", "top", "limit=10", false).Endpoint ==
		"/api/v1/app/leaderboard/top?userId=user-720&limit=10", "legacy top without board key is unchanged");
	const FLeaderboardRequestPlan LegacyPrevious = BuildLeaderboardReadPlan("user-720", "  ", "top", "limit=10", true);
	Require(!LegacyPrevious.bShouldSend && LegacyPrevious.ErrorCode == LeaderboardCodeBoardKeyRequired,
		"the previous period without a board key must fail locally");
	Require(BuildLeaderboardReadPlan("", "weekly", "top", "limit=10", false).ErrorCode == LeaderboardCodeSessionRequired,
		"a read without user must fail locally");

	// ---- TASK-1168: reward status and claim plans -------------------------------------------
	const FLeaderboardRequestPlan RewardPlan = BuildLeaderboardRewardStatusPlan("user-720", "session-token-720", "weekly");
	Require(RewardPlan.bShouldSend && RewardPlan.Verb == "GET" && RewardPlan.bUseSessionToken, "reward status plan");
	Require(RewardPlan.Endpoint == "/api/v1/app/leaderboards/weekly/reward?userId=user-720", "reward status endpoint");
	Require(BuildLeaderboardRewardStatusPlan("user-720", "", "weekly").ErrorCode == LeaderboardCodeSessionRequired,
		"reward status needs a session");
	Require(BuildLeaderboardRewardStatusPlan("user-720", "session-token-720", "").ErrorCode == LeaderboardCodeBoardKeyRequired,
		"reward status needs a board key");

	const FLeaderboardRequestPlan ClaimPlan = BuildLeaderboardRewardClaimPlan("user-720", "session-token-720", "weekly");
	Require(ClaimPlan.bShouldSend && ClaimPlan.Verb == "POST" && ClaimPlan.bUseSessionToken, "claim plan");
	Require(ClaimPlan.Endpoint == "/api/v1/app/leaderboards/weekly/reward/claim", "claim endpoint");
	Require(ClaimPlan.BodyJson == "{\"userId\":\"user-720\"}", "claim body must carry the user id only");
	Require(ClaimPlan.BodyJson.find("rank") == std::string::npos && ClaimPlan.BodyJson.find("amount") == std::string::npos,
		"the client never sends rank or amounts");
	Require(!BuildLeaderboardRewardClaimPlan("", "session-token-720", "weekly").bShouldSend, "claim needs a user");
	Require(!BuildLeaderboardRewardClaimPlan("user-720", "", "weekly").bShouldSend, "claim needs a session");
	Require(BuildLeaderboardRewardClaimPlan("user-720", "session-token-720", " ").ErrorCode == LeaderboardCodeBoardKeyRequired,
		"claim needs a board key");

	const auto Bonus = BuildLeaderboardRewardStatusPlan("user-720", "session-token-720", " weekly ", true);
	const auto BonusClaim = BuildLeaderboardRewardClaimPlan("user-720", "session-token-720", "weekly", true);
	Require(Bonus.bShouldSend && BonusClaim.bShouldSend && BonusClaim.BodyJson == ClaimPlan.BodyJson, "same player only");
	Require(!BuildLeaderboardRewardStatusPlan("user-720", "", "weekly", true).bShouldSend
		&& !BuildLeaderboardRewardClaimPlan("user-720", "", "weekly", true).bShouldSend, "bonus still requires a session");
	Require(BuildLeaderboardRewardStatusPlan("a&b", "session", "a/b", true).Endpoint ==
		"/api/v1/app/leaderboards/a%2Fb/reward?userId=a%26b&community=true", "bonus query escapes both ids");

	// ---- TASK-1168: claim error codes ---------------------------------------------------------
	Require(IsRewardClaimRetryable(LeaderboardCodeRewardConflict), "REWARD_CONFLICT may be sent again");
	Require(IsRewardClaimRetryable("RATE_LIMITED"), "429 after the client's retries may be sent again");
	Require(IsRewardClaimRetryable("CONNECTION_FAILED") && IsRewardClaimRetryable("SERVER_ERROR"), "network and 5xx");
	Require(!IsRewardClaimRetryable(LeaderboardCodeNoReward), "NO_REWARD is final");
	Require(!IsRewardClaimRetryable(LeaderboardCodeRewardNotFinal), "REWARD_NOT_FINAL only changes with time");
	Require(!IsRewardClaimRetryable(LeaderboardCodeSessionRequired) && !IsRewardClaimRetryable(LeaderboardCodeBoardKeyRequired),
		"local codes are not retryable");
	Require(std::string(LeaderboardCodePeriodClosed) == "PERIOD_CLOSED", "validated submit code of a closed period");

	// ---- Wire: every plan against a loopback server -----------------------------------------
	const std::string SubmitRequest = [&]() {
		std::string Request = "POST " + Plan.Endpoint + " HTTP/1.1\r\nHost: 127.0.0.1\r\n";
		for (const auto& Header : BuildHeaders("project-key-720", "session-token-720", Plan.bUseSessionToken))
		{
			Request += Header.first + ": " + Header.second + "\r\n";
		}
		return Request + "Content-Type: application/json\r\nContent-Length: " + std::to_string(Plan.BodyJson.size()) +
			"\r\nConnection: close\r\n\r\n" + Plan.BodyJson;
	}();
	const FLeaderboardRequestPlan PreviousTop = BuildLeaderboardReadPlan("user-720", "weekly", "top", "limit=10", true);

	const std::string RewardBody = "{\"status\":\"AVAILABLE\",\"period\":{\"start\":\"2026-11-23T00:00:00Z\","
		"\"end\":\"2026-11-30T00:00:00Z\",\"finalAt\":\"2026-11-30T01:00:00Z\",\"standingsFinal\":true},"
		"\"rank\":2,\"values\":[{\"key\":\"gold\",\"amount\":500}],\"claimableUntil\":\"2026-12-07T00:00:00Z\"}";
	const std::string NoPreviousBody = "{\"status\":404,\"error\":\"Not Found\",\"code\":\"NO_PREVIOUS_PERIOD\","
		"\"message\":\"No previous period\",\"path\":\"/api/v1/app/leaderboards/weekly/top\"}";
	const std::vector<FExchange> Exchanges = {
		{"POST /api/v1/app/leaderboards/season%20one/submit HTTP/1.1",
			{"X-API-Key: project-key-720", "Authorization: Bearer session-token-720", Plan.BodyJson}, {},
			HttpResponse("200 OK", "{}")},
		{"GET /api/v1/app/leaderboards/weekly/top?userId=user-720&limit=10 HTTP/1.1",
			{"X-API-Key: project-key-720"}, {"period="},
			HttpResponse("200 OK", "{\"entries\":[]}")},
		{"GET /api/v1/app/leaderboards/weekly/top?userId=user-720&limit=10&period=previous HTTP/1.1",
			{"X-API-Key: project-key-720"}, {},
			HttpResponse("404 Not Found", NoPreviousBody)},
		{"GET /api/v1/app/leaderboards/weekly/reward?userId=user-720 HTTP/1.1",
			{"Authorization: Bearer session-token-720"}, {},
			HttpResponse("200 OK", RewardBody)},
		{"POST /api/v1/app/leaderboards/weekly/reward/claim HTTP/1.1",
			{"Authorization: Bearer session-token-720", "{\"userId\":\"user-720\"}"}, {"rank", "amount"},
			HttpResponse("200 OK", "{\"alreadyClaimed\":false}")},
		{"POST /api/v1/app/leaderboards/weekly/reward/claim HTTP/1.1",
			{"Authorization: Bearer session-token-720", "{\"userId\":\"user-720\"}"}, {"rank", "amount"},
			HttpResponse("200 OK", "{\"alreadyClaimed\":true}")},
		{"GET /api/v1/app/leaderboards/weekly/reward?userId=user-720&community=true HTTP/1.1",
			{"Authorization: Bearer session-token-720"}, {},
			HttpResponse("200 OK", "{\"status\":\"AVAILABLE\"}")},
		{"POST /api/v1/app/leaderboards/weekly/reward/claim?community=true HTTP/1.1",
			{"Authorization: Bearer session-token-720", "{\"userId\":\"user-720\"}"}, {"rank", "amount"},
			HttpResponse("200 OK", "{\"alreadyClaimed\":false}")},
	};
	const std::vector<std::string> Requests = {
		SubmitRequest, BuildRawRequest(CurrentTop), BuildRawRequest(PreviousTop), BuildRawRequest(RewardPlan),
		BuildRawRequest(ClaimPlan), BuildRawRequest(ClaimPlan), BuildRawRequest(Bonus), BuildRawRequest(BonusClaim)};

	std::atomic<bool> Ready = false;
	std::exception_ptr ServerFailure;
	std::thread Server([&]() {
		try
		{
			const int ServerSocket = socket(AF_INET, SOCK_STREAM, 0);
			Require(ServerSocket >= 0, "could not create server socket");
			int Reuse = 1;
			setsockopt(ServerSocket, SOL_SOCKET, SO_REUSEADDR, &Reuse, sizeof(Reuse));
			sockaddr_in Address{};
			Address.sin_family = AF_INET;
			Address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			Address.sin_port = htons(Port);
			Require(bind(ServerSocket, reinterpret_cast<sockaddr*>(&Address), sizeof(Address)) == 0, "bind failed");
			Require(listen(ServerSocket, 1) == 0, "listen failed");
			Ready = true;
			for (const FExchange& Expected : Exchanges)
			{
				const int Client = accept(ServerSocket, nullptr, nullptr);
				Require(Client >= 0, "accept failed");
				const std::string Request = ReceiveRequest(Client);
				Require(Request.rfind(Expected.RequestLine, 0) == 0, ("unexpected request line: " + Request.substr(0, Request.find("\r\n"))).c_str());
				for (const std::string& Part : Expected.Contains)
				{
					Require(Request.find(Part) != std::string::npos, ("request lacks: " + Part).c_str());
				}
				const std::string Body = Request.substr(Request.find("\r\n\r\n") + 4);
				const std::string Line = Request.substr(0, Request.find("\r\n"));
				for (const std::string& Part : Expected.Absent)
				{
					Require(Line.find(Part) == std::string::npos && Body.find(Part) == std::string::npos,
						("request must not carry: " + Part).c_str());
				}
				send(Client, Expected.Response.data(), Expected.Response.size(), 0);
				close(Client);
			}
			close(ServerSocket);
		}
		catch (...)
		{
			ServerFailure = std::current_exception();
			Ready = true;
		}
	});

	while (!Ready)
	{
		std::this_thread::yield();
	}

	std::vector<std::string> Responses;
	for (const std::string& Request : Requests)
	{
		if (ServerFailure)
		{
			break;
		}
		Responses.push_back(Exchange(Request));
	}
	Server.join();
	if (ServerFailure)
	{
		std::rethrow_exception(ServerFailure);
	}
	Require(Responses.size() == Requests.size(), "not every request was answered");
	Require(Responses[0].find("200 OK") != std::string::npos, "contract server did not accept the submit");
	Require(Responses[1].find("200 OK") != std::string::npos, "current period read");
	Require(Responses[2].find("404 Not Found") != std::string::npos && Responses[2].find("\"code\":\"NO_PREVIOUS_PERIOD\"") != std::string::npos,
		"previous period without one is 404 NO_PREVIOUS_PERIOD");
	Require(Responses[3].find("\"status\":\"AVAILABLE\"") != std::string::npos, "reward status answer");
	Require(Responses[4].find("\"alreadyClaimed\":false") != std::string::npos, "first claim");
	Require(Responses[5].find("\"alreadyClaimed\":true") != std::string::npos, "repeat claim is answered alreadyClaimed");

	std::cout << "Unreal SDK leaderboard transport contract passed\n";
	return 0;
}
