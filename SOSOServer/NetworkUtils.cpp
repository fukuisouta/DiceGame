//--------------------------------------------------------------------------------------
// File: NetworkUtils.cpp
// 作成者: 福井爽太
// 概要: ローカルマシンのIPv4アドレス取得などネットワーク関連ユーティリティクラスの実装
//--------------------------------------------------------------------------------------
#include "NetworkUtils.h"
#include <cstring>
#include <iostream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

// ============================================================================
// 内部定数・プラットフォーム別IPv4取得ヘルパー
// ============================================================================
namespace NetworkUtilsConstants
{
    constexpr size_t HOST_NAME_BUFFER_SIZE = 256;         // ホスト名取得用バッファサイズ
    constexpr const char* LOOPBACK_IP_STR = "127.0.0.1";  // ループバックIPv4アドレス
    constexpr const char* LINK_LOCAL_PREFIX = "169.254."; // リンクローカルアドレス接頭辞
}

namespace
{
#ifdef _WIN32
    std::vector<std::string> GetWindowsIPAddresses()
    {
        std::vector<std::string> ipList = {};
        char hostName[NetworkUtilsConstants::HOST_NAME_BUFFER_SIZE] = { 0 };
        if (gethostname(hostName, sizeof(hostName)) == SOCKET_ERROR)
        {
            return ipList;
        }

        addrinfo hints = {};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;

        addrinfo* result = nullptr;
        if (getaddrinfo(hostName, nullptr, &hints, &result) != 0)
        {
            return ipList;
        }

        for (addrinfo* ptr = result; ptr != nullptr; ptr = ptr->ai_next)
        {
            const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(ptr->ai_addr);
            char ipStr[INET_ADDRSTRLEN] = { 0 };
            inet_ntop(AF_INET, &(ipv4->sin_addr), ipStr, sizeof(ipStr));
            ipList.emplace_back(ipStr);
        }

        freeaddrinfo(result);
        return ipList;
    }
#else
    std::vector<std::string> GetPosixIPAddresses()
    {
        std::vector<std::string> ipList = {};
        struct ifaddrs* ifaddr = nullptr;
        if (getifaddrs(&ifaddr) == -1)
        {
            return ipList;
        }

        for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next)
        {
            if (ifa->ifa_addr == nullptr)
            {
                continue;
            }
            if (ifa->ifa_addr->sa_family == AF_INET)
            {
                const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(ifa->ifa_addr);
                char ipStr[INET_ADDRSTRLEN] = { 0 };
                inet_ntop(AF_INET, &(ipv4->sin_addr), ipStr, sizeof(ipStr));
                ipList.emplace_back(ipStr);
            }
        }

        freeifaddrs(ifaddr);
        return ipList;
    }
#endif
}

std::vector<std::string> NetworkUtils::GetLocalIPAddresses()
{
#ifdef _WIN32
    return GetWindowsIPAddresses();
#else
    return GetPosixIPAddresses();
#endif
}

std::string NetworkUtils::GetPrimaryLocalIP()
{
    const std::vector<std::string> ipList = GetLocalIPAddresses();
    // ループバックおよびリンクローカルアドレスを除外し、LAN内の有効なIPv4を優先して返す
    for (const auto& ip : ipList)
    {
        if (ip != NetworkUtilsConstants::LOOPBACK_IP_STR &&
            ip.find(NetworkUtilsConstants::LINK_LOCAL_PREFIX) != 0)
        {
            return ip;
        }
    }
    return NetworkUtilsConstants::LOOPBACK_IP_STR;
}