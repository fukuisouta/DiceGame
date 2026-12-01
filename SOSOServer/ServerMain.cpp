//--------------------------------------------------------------------------------------
// File: ServerMain.cpp
// 作成者: 福井爽太
// 概要: 専用ゲームサーバー（SOSOServer）のエントリーポイント
//--------------------------------------------------------------------------------------
#include "SOSOServerEngine.h"

int main()
{
    SOSOServerEngine server = {};

    ServerNetworkConfig config = {};
    config.port = ServerConfigConstants::DEFAULT_PORT;
    config.targetFps = ServerConfigConstants::DEFAULT_TARGET_FPS;

    if (server.Initialize(config))
    {
        server.Run();
    }

    return 0;
}