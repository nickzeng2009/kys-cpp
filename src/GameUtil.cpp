#include "GameUtil.h"
#include "strfunc.h"
#ifdef __ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <filesystem>
#endif

GameUtil::GameUtil()
{
    loadFile(GameUtil::PATH() + "config/kysmod.ini");
}

GameUtil::~GameUtil()
{
}

void GameUtil::saveConfig()
{
    saveFile(GameUtil::PATH() + "config/kysmod.ini");
}

void GameUtil::selectAndroidGamePath()
{
    const std::string root = "/sdcard/kys-cpp/";
    const std::string default_path = root + "game/";
    const std::string games_ini = root + "games.ini";
    if (!filefunc::fileExist(games_ini))
    {
        PATH() = default_path;
        return;
    }

    INIReaderNormal ini;
    if (ini.loadFile(games_ini) != 0)
    {
        PATH() = default_path;
        return;
    }
    int index = ini.getInt("games", "current", 0);
    std::string entry = ini.getString("games", std::to_string(index), "");
    size_t separator = entry.find_last_of(':');
    if (separator == std::string::npos)
    {
        PATH() = default_path;
        return;
    }

    std::string directory = strfunc::trim(entry.substr(separator + 1));
    if (directory.empty() || directory == "." || directory == ".."
        || directory.find_first_of("/\\") != std::string::npos)
    {
        PATH() = default_path;
        return;
    }

    std::string path = root + directory + "/";
    PATH() = filefunc::fileExist(path + "config/kysmod.ini") ? path : default_path;
}

void GameUtil::selectIOSGamePath()
{
#ifdef __ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__
    // iOS 沙盒内 Bundle 只读，配置与存档需可写：首次运行将资源整体拷贝到 Documents 下的副本
    std::string dest_root;
    if (const char* pref = SDL_GetPrefPath("kys-cpp", "kys-cpp"))
    {
        dest_root = pref;
        SDL_free((void*)pref);
    }
    std::string src = "game/";
    if (const char* base = SDL_GetBasePath())
    {
        src = std::string(base) + "game/";
        SDL_free((void*)base);
    }
    std::string dst = dest_root + "game/";
    if (!filefunc::fileExist(dst + "config/kysmod.ini"))
    {
        std::error_code ec;
        std::filesystem::copy(src, dst, std::filesystem::copy_options::recursive, ec);
        // shortcut: 拷贝中断时残留不完整副本，下次启动因缺 config 会整目录重拷，可接受
    }
    // 运行时模板每次启动从包内刷新（2026-11-30）：否则升级安装后 save/0.zip 永远是首启时的旧拷贝，
    // 新开档与读档收敛（Save::applyTemplateMagicSect）都会用到旧模板；它是静态文件，玩家存档 1-11.zip 不受影响。
    // 先拷临时文件再 rename：中断不会截坏运行时模板；失败记日志继续用旧模板
    std::error_code ec_tpl;
    const std::string tpl_tmp = dst + "save/0.zip.tmp";
    std::filesystem::copy_file(src + "save/0.zip", tpl_tmp, std::filesystem::copy_options::overwrite_existing, ec_tpl);
    if (ec_tpl)
    {
        SDL_Log("kys-cpp: template 0.zip refresh failed: %s", ec_tpl.message().c_str());
    }
    else
    {
        std::error_code ec_rename;
        std::filesystem::rename(tpl_tmp, dst + "save/0.zip", ec_rename);
    }
    PATH() = dst;
#endif
}
