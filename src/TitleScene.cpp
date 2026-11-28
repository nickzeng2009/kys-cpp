#include "TitleScene.h"
#include "Audio.h"
#include "BattleScene.h"
#include "Button.h"
#include "Event.h"
#include "Font.h"
#include "GameUtil.h"
#include "INIReader.h"
#include "InputBox.h"
#include "MainScene.h"
#include "Menu.h"
#include "Random.h"
#include "RandomRole.h"
#include "SubScene.h"
#include "TextureManager.h"
#include "UISave.h"
#include "Video.h"
#include "Weather.h"
#include "strfunc.h"
#include <cstdlib>

int TitleScene::getTitleTextureID(int battle_mode)
{
    if (battle_mode == 2)
    {
        return 153;
    }
    return 154;
}

int TitleScene::getTitleTextureY(int texture_id)
{
    auto texture = TextureManager::getInstance()->getTexture("title", texture_id);
    if (texture == nullptr)
    {
        return 0;
    }
    texture->load();
    return (Engine::getInstance()->getUIHeight() - texture->h) / 2;
}

TitleScene::TitleScene()
{
    full_window_ = 1;
    battle_mode_ = GameUtil::getInstance()->getInt("game", "battle_mode");
    menu_ = std::make_shared<Menu>();
    menu_->setPosition(560, 550);
    menu_->addChild<Button>(-180, 0)->setTexture("title", 3, 23, 23);
    menu_->addChild<Button>(20, 0)->setTexture("title", 4, 24, 24);
    menu_->addChild<Button>(220, 0)->setTexture("title", 6, 26, 26);
    menu_load_ = std::make_shared<UISave>();
    menu_load_->setPosition(500, 300);
    //render_message_ = 1;

    if (battle_mode_ == 2)
    {
        auto pe1 = std::make_shared<ParticleExample>();
        pe1->setStyle(ParticleExample::FIRE);
        addChild(pe1);
        pe1->setPosition(490, 80);
        pe1->setSize(20, 20);
    }
    else if (battle_mode_ == 3)
    {
        auto pe1 = std::make_shared<ParticleExample>();
        pe1->setPosition(Engine::getInstance()->getWindowWidth() * 0.15, 0);
        pe1->setStyle(ParticleExample::RAIN);    //先设置位置，再设置样式，有var的问题
        pe1->setTotalParticles(2000);
        pe1->setPosVar({ float(Engine::getInstance()->getWindowWidth() * 0.85), -50 });
        pe1->resetSystem();
        pe1->setEmissionRate(200);
        pe1->setGravity({ 200, 50 });
        addChild(pe1);
    }
    //调试用代码
    //Save::getInstance()->load(5);
    RandomDouble rand;
    int k = rand.rand() * 139;
    k = 1;
    //Event::getInstance()->tryBattle(k, 0);

    //auto  p=std::make_shared<RunNodeFromJson>("../game/Scene.json");
    //addChild(p);
}

TitleScene::~TitleScene()
{
}

void TitleScene::draw()
{
    Engine::getInstance()->fillColor({ 0, 0, 0, 255 }, 0, 0, Engine::getInstance()->getWindowWidth(), Engine::getInstance()->getWindowHeight());
    int title_texture_id = getTitleTextureID(battle_mode_);
    TextureManager::getInstance()->renderTexture("title", title_texture_id, 0, getTitleTextureY(title_texture_id));
    Font::getInstance()->draw(GameUtil::VERSION(), 28, 0, 0);
    return;
    //屏蔽随机头像
    int count = count_ / 20;
    int alpha = 255 - abs(255 - count_ % 510);
    count_++;
    if (alpha == 0)
    {
        RandomDouble r;
        head_id_ = r.rand_int(115);
        head_x_ = r.rand_int(1280 - 150);
        head_y_ = r.rand_int(800 - 150);
    }
    TextureManager::getInstance()->renderTexture("head", head_id_, head_x_, head_y_, { { 255, 255, 255, 255 }, uint8_t(alpha) });
    //TextureManager::getInstance()->renderTexture("title", 150, 240, 150, { 255,255,255,255 }, 255, 0.3, 0.3);
}

void TitleScene::dealEvent(EngineEvent& e)
{
    int r = menu_->run();
    if (r == 0)
    {
        Engine::getInstance()->gameControllerRumble(50, 50, 500);
        Save::getInstance()->load(0);
        std::string name = "";
        auto input = std::make_shared<InputBox>("請輸入姓名：", 30);
        input->setInputPosition(350, 300);
        input->setActionButtons(true);
        input->setText(Save::getInstance()->getRole(0)->Name);
        input->run();
        if (input->getResult() >= 0)
        {
            name = input->getText();
        }
        if (!name.empty())
        {
            // 开局性别选择（2026-11-22）：女主头像用 #999（主人自绘图位，无角色占用；#2 为程靈素/雙兒共用）
            auto gender_menu = std::make_shared<MenuText>();
            gender_menu->setStrings({ "俠士（男）", "俠女（女）" });
            gender_menu->setPosition(350, 300);
            int gender = gender_menu->run();
            if (gender >= 0)
            {
                auto player = Save::getInstance()->getRole(0);
                player->Sexual = gender;    // 0 男 1 女
                player->HeadID = gender == 1 ? 999 : 0;
            }
            auto random_role = std::make_shared<RandomRole>();
            random_role->setRole(Save::getInstance()->getRole(0));
            random_role->setRoleName(name);
            if (random_role->runAtPosition(300, 0) == 0)
            {
                MainScene::getInstance()->setManPosition(Save::getInstance()->MainMapX, Save::getInstance()->MainMapY);
                MainScene::getInstance()->setTowards(1);
                int s = GameUtil::getInstance()->getInt("constant", "begin_scene", 70);
                int x = GameUtil::getInstance()->getInt("constant", "begin_sx", 19);
                int y = GameUtil::getInstance()->getInt("constant", "begin_sy", 20);
                MainScene::getInstance()->forceEnterSubScene(s, x, y, GameUtil::getInstance()->getInt("constant", "begin_event", -1));
                MainScene::getInstance()->run();
            }
        }
    }
    if (r == 1)
    {
        if (menu_load_->run() >= 0)
        {
            //Save::getInstance()->getRole(0)->MagicLevel[0] = 900;    //测试用
            MainScene::getInstance()->run();
        }
    }
    if (r == 2)
    {
        setExit(true);
        exit(0);    //强制退出，否则在Android下可能退不完全
    }
}

void TitleScene::onEntrance()
{
    // 测试钩子：KYS_AUTOTEST_LOAD=<存档号> 或 <存档号>:<图>:<x>,<y>
    // （M5 固定少林 28(44,32)；M6 泛化到八派地图，缺省保持少林）
    if (const char* at = getenv("KYS_AUTOTEST_LOAD"))
    {
        int n = atoi(at), map = 28, x = 44, y = 32;
        if (const char* p1 = strchr(at, ':'))
        {
            map = atoi(p1 + 1);
            if (const char* p2 = strchr(p1 + 1, ':'))
            {
                x = atoi(p2 + 1);
                if (const char* p3 = strchr(p2 + 1, ',')) { y = atoi(p3 + 1); }
            }
        }
        LOG("[autotest] load {} and enter map {} ({},{})\n", n, map, x, y);
        if (Save::getInstance()->load(n))
        {
            // 测试钩子：KYS_AUTOTEST_CIFA=<事件号> 读档后直接运行 script/event-cifa/<事件号>.cifa（无头回归现有事件脚本）。
            // 事件内的战斗仍需按键（选人菜单），但 tryBattle 的缩放日志在战斗开始前就会输出，足以回归"缩放是否被误触发"
            if (const char* ac = getenv("KYS_AUTOTEST_CIFA"))
            {
                auto path = std::format("{}script/event-cifa/{}.cifa", GameUtil::PATH(), ac);
                LOG("[autotest] run event cifa {}\n", path);
                Event::getInstance()->callEvent(atoi(ac), nullptr);
                LOG("[autotest] cifa done\n");
                exit(0);
            }
            // 测试钩子：KYS_AUTOTEST_TEX="<组>:<帧>[,<帧>...][;<组>:<帧>...]" 对任意帧号调 renderTexture，
            // 回归"越界帧静默跳过不生成占位"（如 eft/eft024 只有 0-6 帧，战斗特效尾段帧号会到 7-9）。
            // 看日志：越界帧不应出现 placeholder texture 行；组内空洞（缺的人物头像）才应生成
            if (const char* at = getenv("KYS_AUTOTEST_TEX"))
            {
                for (auto& item : strfunc::splitString(at, ";"))
                {
                    auto colon = item.find(':');
                    if (colon == std::string::npos) { continue; }
                    auto group = item.substr(0, colon);
                    for (auto& s : strfunc::splitString(item.substr(colon + 1), ","))
                    {
                        int num = atoi(s.c_str());
                        LOG("[autotest] render {}/{} group_count={}\n", group, num, TextureManager::getInstance()->getTextureGroupCount(group));
                        TextureManager::getInstance()->renderTexture(group, num, 200, 200);
                    }
                }
                LOG("[autotest] tex done\n");
                exit(0);
            }
            // 测试钩子：KYS_AUTOTEST_BATTLE=<战斗号>[:<level_delta>] 读档后直接开战（选人菜单需外部按键确认，配 AUTOBATTLE 无头回归）
            if (const char* ab = getenv("KYS_AUTOTEST_BATTLE"))
            {
                int delta = 0;
                if (const char* d = strchr(ab, ':')) { delta = atoi(d + 1); }
                LOG("[autotest] battle {} delta {}\n", atoi(ab), delta);
                Event::getInstance()->tryBattle(atoi(ab), 0, delta);
                LOG("[autotest] battle done\n");
                exit(0);
            }
            // 测试钩子：KYS_AUTOTEST_CURE 读档后对角色 0 施加四状态 → cureBattleStatus 解除 → 校验，
            // 回归"辅助武功解除麻痹/烧伤/混乱/冰冻、中毒不受影响、位图按位生效、#180 数据=15"（不依赖战斗状态，无需进战斗）
            if (getenv("KYS_AUTOTEST_CURE"))
            {
                auto r = Save::getInstance()->getRole(0);
                auto battle = std::make_shared<BattleScene>();
                auto m180 = Save::getInstance()->getMagic(180);
                int failed = 0;
                auto check = [&](const char* name, bool ok)
                {
                    LOG("[autotest] cure {} {}\n", ok ? "PASS" : "FAIL", name);
                    if (!ok) { failed++; }
                };
                auto all_clear = [&]() { return !r->StatusPara && !r->StatusBurn && !r->StatusConfuse && !r->StatusFrozen; };
                r->StatusPara = r->StatusBurn = r->StatusConfuse = r->StatusFrozen = 1;
                r->Poison = 40;
                battle->cureBattleStatus(r, 15);
                check("mask 15 clears all four", all_clear());
                check("poison untouched", r->Poison == 40);
                battle->cureBattleStatus(r, 15);
                check("repeat is no-op", all_clear());
                r->StatusPara = r->StatusBurn = r->StatusConfuse = r->StatusFrozen = 1;
                battle->cureBattleStatus(r, 1);
                check("mask 1 clears para only", !r->StatusPara && r->StatusBurn && r->StatusConfuse && r->StatusFrozen);
                battle->cureBattleStatus(r, 14);
                check("mask 14 clears the rest", all_clear());
                check("magic 180 mask is 15", m180 && m180->CureStatus == 15);
                // get*() 按「编号」列取值（2026-11-28 修复：此前按物理行序，ccjh 段有空洞/乱序导致错位或越界）
                auto save = Save::getInstance();
                auto magicName = [&](int id) { auto m = save->getMagic(id); return m ? m->Name : std::string("(null)"); };
                auto roleName = [&](int id) { auto p = save->getRole(id); return p ? p->Name : std::string("(null)"); };
                check("getMagic(180) is 临济十二庄, ID 180", magicName(180) == "临济十二庄" && m180 && m180->ID == 180);
                check("getMagic(107) is 龙爪功", magicName(107) == "龙爪功");
                check("getMagic(213) is 弹指神通", magicName(213) == "弹指神通");
                check("getMagic(221) is 旋风扫叶腿", magicName(221) == "旋风扫叶腿");
                check("getRole(1130) is 贝绣仪", roleName(1130) == "贝绣仪");
                check("getRole(1000) valid, ID 1000", save->getRole(1000) && save->getRole(1000)->ID == 1000);
                check("getRole(320) is hole", save->getRole(320) == nullptr);
                check("getMagic(93) is hole", save->getMagic(93) == nullptr);
                check("getMagic(102) is hole (达摩剑 removed)", save->getMagic(102) == nullptr);    // 2026-11-28 与原版 59 近名重复，主人裁定删除
                check("getMagic(59) is 達摩劍法", magicName(59) == "達摩劍法");
                check("getRole(0).ID == 0", r && r->ID == 0);
                check("getRoles().size() == 532", save->getRoles().size() == 532);
                LOG("[autotest] cure getMagic(180) -> \"{}\"\n", magicName(180));
                LOG("[autotest] cure done, failed={}\n", failed);
                exit(failed ? 1 : 0);
            }
            // 测试钩子：KYS_AUTOTEST_PRACTICE=<角色号>:<物品号> 读档后直接走修成结算，回归"属性型秘籍每人仅一次"
            // （指派 → 只修成一次并脱手 → 再指派被拒 → 直接 useItem 不叠加 → 他书不受影响 → 存回该档以便 sqlite 读回新列）
            if (const char* ap = getenv("KYS_AUTOTEST_PRACTICE"))
            {
                int role_id = atoi(ap), item_id = 0;
                if (const char* p = strchr(ap, ':')) { item_id = atoi(p + 1); }
                auto save = Save::getInstance();
                auto r = save->getRole(role_id);
                auto item = save->getItem(item_id);
                int failed = 0;
                auto check = [&](const char* name, bool ok)
                {
                    LOG("[autotest] practice {} {}\n", ok ? "PASS" : "FAIL", name);
                    if (!ok) { failed++; }
                };
                check("role and item exist", r && item);
                if (r && item)
                {
                    int max_mp = Role::getMaxValue()->MP;
                    int before = r->MaxMP;
                    r->equip(item);
                    check("assigned", r->PracticeItem == item->ID && item->User == role_id);
                    check("can use before", r->canUseItem(item));
                    r->ExpForItem = Role::getMaxValue()->Exp;
                    int count = 0;
                    while (r->canFinishedItem()) { r->useItem(item); count++; }
                    check("practiced exactly once", count == 1);
                    check("bonus applied once", r->MaxMP - before == (std::min)(item->AddMaxMP, max_mp - before));
                    check("released", r->PracticeItem == -1 && item->User == -1);
                    check("cannot use again", !r->canUseItem(item));
                    before = r->MaxMP;
                    r->ExpForItem = Role::getMaxValue()->Exp;
                    r->useItem(item);
                    check("direct useItem adds nothing", r->MaxMP == before);
                    r->PracticeItem = item->ID;
                    check("cannot finish when reassigned", !r->canFinishedItem());
                    r->PracticeItem = -1;
                    check("other book still usable", r->canUseItem(save->getItem(39)));
                    LOG("[autotest] practice mask={}\n", r->PracticedBookMask);
                    check("saved", save->save(n));
                }
                LOG("[autotest] practice done, failed={}\n", failed);
                exit(failed ? 1 : 0);
            }
            MainScene::getInstance()->forceEnterSubScene(map, x, y);
            MainScene::getInstance()->run();
            LOG("[autotest] done\n");
            exit(0);
        }
        LOG("[autotest] load {} failed\n", n);
    }
    Video v(Engine::getInstance()->getWindow());
    v.playVideo(GameUtil::PATH() + "movie/1.mp4");
    Audio::getInstance()->playMusic(16);
}
