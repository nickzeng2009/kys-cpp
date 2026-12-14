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
        bool has_xy = false;    //显式写了坐标（图号 -1 时用于把主角放到大地图指定格）
        if (const char* p1 = strchr(at, ':'))
        {
            map = atoi(p1 + 1);
            if (const char* p2 = strchr(p1 + 1, ':'))
            {
                has_xy = true;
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
                // KYS_AUTOTEST_CIFA_SAVE=1：脚本跑完存到 99 号槽，供外部 sqlite 读回脚本写入的状态（探针式回归）
                if (getenv("KYS_AUTOTEST_CIFA_SAVE")) { Save::getInstance()->save(99); LOG("[autotest] cifa saved to 99\n"); }
                exit(0);
            }
            // 测试钩子：KYS_AUTOTEST_MENU_PAGE=<项数> 建一个长清单菜单、把选中项放到第 2 页、停 600 帧，供 MCP capture_screen 看分页版面（2026-12-13）
            if (const char* amp = getenv("KYS_AUTOTEST_MENU_PAGE"))
            {
                std::vector<std::string> items;
                auto parts = strfunc::splitString(amp, ":");    // <项数>[:<起始项下标>]：起始项决定截图的是哪一页
                int n = atoi(parts[0].c_str()), start = parts.size() > 1 ? atoi(parts[1].c_str()) : (n > 25 ? 25 : 0);
                for (int i = 1; i <= n; i++) { items.push_back(std::format("第 {} 項", i)); }
                auto menu = std::make_shared<MenuText>(items);
                menu->setPosition(260, 150);
                menu->setStartItem(start);
                menu->setStayFrame(600);
                menu->run();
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
                check("getMagic(187) is hole (左右搏击之术 removed)", save->getMagic(187) == nullptr);    // 2026-11-29 非攻击技能：引擎原生左右互搏是人物属性，主人裁定删除
                int dodge_alive = 0;    // 2026-12-13 主人裁定删除的 ccjh 身法（dodge）15 门：防复活（同 #102 / #187 先例）
                for (int id : {115, 128, 129, 131, 143, 145, 161, 170, 173, 185, 188, 196, 202, 212, 214}) { dodge_alive += save->getMagic(id) != nullptr; }
                check("getMagic(115/128/129/131/143/145/161/170/173/185/188/196/202/212/214) are holes (15 身法 removed)", dodge_alive == 0);
                // 门派槽 28（2026-12-13）：每派 28 槽都能读、值只能是空槽（-1 / 0）或存在的武功；价目表 28 项且越界为 0
                auto event = Event::getInstance();
                int price_bad = event->getSectMagicCount() != SECT_MAGIC_SLOTS || event->getSectMagicPrice(SECT_MAGIC_SLOTS) != 0
                    || event->getSectMagicPrice(0) != 60 || event->getSectMagicPrice(11) != 150 || event->getSectMagicPrice(27) != 150;
                int slot_bad = 0;
                for (int s = 0; s < save->getSectCount(); s++)
                {
                    auto sect = save->getSect(s);
                    for (int k = 0; sect && k < SECT_MAGIC_SLOTS; k++)
                    {
                        slot_bad += (sect->Magics[k] > 0 && !save->getMagic(sect->Magics[k])) || sect->Magics[k] < -1;
                    }
                }
                check("sect 28 slots: every value is empty or an existing magic", slot_bad == 0);
                check("sect magic price table: 28 entries (slot0 60 / slot11 150 / slot27 150), out-of-range 0", price_bad == 0);
                event->goToSubMap(9999, 1, 1);    // 帶路函数：标题界面不在子场景里、图号也不存在——必须静默忽略，不崩
                check("goToSubMap outside a sub scene / with an unknown map is ignored", true);
                {   // 长清单分页：29 项两页（22 + 7）；到页边界翻页、到头绕回；只显示当前页、条目从页顶排
                    auto shown = [](MenuText& m) { int n = 0; for (int i = 0; i < 29; i++) { n += m.getChild(i)->getVisible() ? 1 : 0; } return n; };
                    auto menu = std::make_shared<MenuText>(std::vector<std::string>(29, "项"));
                    menu->setPosition(260, 150);
                    menu->layoutPage();
                    int a = menu->findNextVisibleChild(21, DirectDown), b = menu->findNextVisibleChild(28, DirectDown), c = menu->findNextVisibleChild(22, DirectUp);
                    check("MenuText pages: 29 items -> page 1 shows 22, height 22 rows", shown(*menu) == 22 && menu->getHeight() == 25 * 22);
                    check("MenuText pages: Down at 21 -> 22 (page 2), Down at 28 -> 0 (wrap), Up at 22 -> 21", a == 22 && b == 0 && c == 21);
                    check("MenuText pages: back on page 1 after wrap-around, rows keep the menu position (260,150) and stay on screen",
                          shown(*menu) == 22 && menu->getChild(21)->getY() == 150 + 21 * 25 && menu->getChild(21)->getY() + 25 <= 720 && menu->getChild(21)->getX() == 260 && !menu->getChild(28)->getVisible());
                    check("MenuText pages: page 2 shows items 22-28 stacked from the top, height 7 rows",
                          menu->findNextVisibleChild(21, DirectDown) == 22 && shown(*menu) == 7 && menu->getChild(22)->getY() == 150 && menu->getChild(28)->getY() == 150 + 6 * 25 && menu->getHeight() == 25 * 7);
                    menu->setStartItem(25);
                    menu->onEntrance();
                    check("MenuText pages: start item on page 2 -> that page is shown and highlighted",
                          menu->getChild(25)->getVisible() && !menu->getChild(0)->getVisible() && menu->getActiveChildIndex() == 25);
                    EngineEvent e;    // 走 Menu::dealEvent 的完整按键路径（外部按键会被真实键鼠污染，这里自己造事件）
                    e.type = EVENT_KEY_DOWN;
                    auto press = [&](int key) { e.key.key = key; menu->dealEvent(e); return menu->getActiveChildIndex(); };
                    check("MenuText pages via dealEvent: Down 25 -> 26 -> 27 -> 28 -> 0 (wrap to page 1) -> 1",
                          press(K_DOWN) == 26 && press(K_DOWN) == 27 && press(K_DOWN) == 28 && press(K_DOWN) == 0 && menu->getChild(0)->getVisible() && !menu->getChild(28)->getVisible() && press(K_DOWN) == 1);
                    check("MenuText pages via dealEvent: Up 1 -> 0 -> 28 (back to page 2) -> 27",
                          press(K_UP) == 0 && press(K_UP) == 28 && menu->getChild(28)->getVisible() && !menu->getChild(0)->getVisible() && press(K_UP) == 27);
                }
                // 门派归属字段化（2026-11-30）：magic.门派 是相克/STAB 唯一来源；读档后由模板按编号收敛（Save::applyTemplateMagicSect）。
                // KYS_AUTOTEST_TEMPLATE_ZIP=<缺列或不存在的 0.zip> 回归 templateMagicSect 的两条真实回退分支
                // （配夹具 b：save/12.zip 门派列全置 -1，内存须保持 -1；夹具由 tools/make_sect_fixture.py 生成）
                const bool no_tpl = getenv("KYS_AUTOTEST_TEMPLATE_ZIP") != nullptr;
                const auto& tse = save->templateMagicSect();
                check(no_tpl ? "fallback: template map empty" : "template magic sect map has >=150 rows", no_tpl ? tse.empty() : tse.size() >= 150);    // 下限留余量：加删数据都不必改钩子（2026-12-13 删 15 门身法后 183 行；曾写 200 / 190）
                int sect_bad = 0, non_minus1 = 0;
                for (auto m : save->getMagics())
                {
                    if (auto it = tse.find(m->ID); it != tse.end() && it->second != m->Sect) { sect_bad++; }
                    if (m->Sect != -1) { non_minus1++; }
                }
                check(no_tpl ? "fallback: every magic keeps save value -1 (fixture b)" : "magic sect == template for all rows", no_tpl ? non_minus1 == 0 : sect_bad == 0);
                auto sect_by_id = [&](int id) { for (auto m : save->getMagics()) { if (m->ID == id) { return m->Sect; } } return -99; };    // getMagic(0) 对占位 0 号返回空，统一遍历取值
                check("magic 0 普通攻擊 sect == -1 散人", sect_by_id(0) == -1);
                if (!no_tpl)
                {
                    check("getMagic(12).Sect == 9 雪山", sect_by_id(12) == 9);
                    check("getMagic(110).Sect == 0 少林", sect_by_id(110) == 0);
                    check("getMagic(142).Sect == 12 白驼", sect_by_id(142) == 12);
                    check("getMagic(59).Sect == 0 少林", sect_by_id(59) == 0);
                }
                Role atk, def, mj;    // 仅作倍率计算的属性载体（Role 非 RunNode），不入节点树
                atk.SectID = 0;    // 少林
                def.SectID = -1;    // 散人（Normal 列：少林→散人 = 1）
                mj.SectID = 3;     // 明教（少林→明教 = 0.5）
                auto magic104 = save->getMagic(104), magic110 = save->getMagic(110);
                int stab = battle->applySectTypeMultiplier(100, &atk, &def, magic104);
                check(no_tpl ? "fallback: 少林 role + 104 stays Normal -> 100" : "STAB: 少林 role + 104 伏魔剑(少林) -> 150", stab == (no_tpl ? 100 : 150));
                int cross = battle->applySectTypeMultiplier(100, &mj, &def, magic110);
                check("no STAB: 明教 role + 110 拈花指(少林) -> 100", cross == 100);
                if (!no_tpl)
                {
                    check("STAB x chart: 少林 role + 104 vs 明教 0.5 -> 75", battle->applySectTypeMultiplier(100, &atk, &mj, magic104) == 75);    // 100×1.5×0.5
                }
                Magic probe{};    // 钳位：越界 / 负值 / 空指针一律 Normal，不得越界读表（SECT_TYPE_N=14 定义在 BattleScene.cpp 匿名空间）
                for (int bad_sect : {14, 99, -2})
                {
                    probe.Sect = bad_sect;
                    check("clamp: out-of-range Sect -> Normal (100, no STAB)", battle->applySectTypeMultiplier(100, &atk, &def, &probe) == 100);
                }
                check("null magic -> Normal (100)", battle->applySectTypeMultiplier(100, &atk, &def, nullptr) == 100);
                check("getRole(0).ID == 0", r && r->ID == 0);
                check("getRoles().size() >= 535", save->getRoles().size() >= 535);
                // 免疫状态（2026-12-06）：magic「免疫状态」位图，所会武功带对应位则该状态施加无效；#222 金烏刀法 = 8（冰冻）
                auto m222 = save->getMagic(222);
                check("magic 222 immune bitmap is 8", m222 && m222->ImmuneStatus == 8);
                check("only 222 carries an immune bit", [&]() {
                    for (auto m : save->getMagics()) { if (m->ID != 222 && m->ImmuneStatus != 0) { return false; } }
                    return true;
                }());
                int free_slot = -1;
                for (int k = 0; k < ROLE_MAGIC_COUNT && free_slot < 0; k++)
                {
                    if (r->MagicID[k] <= 0) { free_slot = k; }
                }
                check("role 0 has a free magic slot", free_slot >= 0);
                if (m222 && free_slot >= 0)
                {
                    int old_id = r->MagicID[free_slot];
                    r->StatusPara = r->StatusBurn = r->StatusConfuse = r->StatusFrozen = 0;
                    battle->applyBattleStatus(r, 5);
                    check("without the magic, frozen applies", r->StatusFrozen == 1);
                    r->StatusFrozen = 0;
                    r->MagicID[free_slot] = 222;
                    battle->applyBattleStatus(r, 5);
                    check("golden crow learner is immune to frozen", r->StatusFrozen == 0);
                    battle->applyBattleStatus(r, 1);
                    check("immunity does not cover other statuses", r->StatusPara == 1);
                    check("learner is not immune to poison type", !r->isImmuneToBattleStatus(2));
                    r->MagicID[free_slot] = old_id;
                    r->StatusPara = 0;
                }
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
                    // 模板档（0）绝不回写：引擎存盘按自己的表结构重建（丢占位列/列默认值/列序），
                    // 2026-12-06 误用 LOAD=0 跑本钩子把 0.zip 重写，靠雪山批次前的备份重放才恢复。本钩子只用于专用测试档
                    check("refuse to save template slot 0", n != 0);
                    if (n != 0) { check("saved", save->save(n)); }
                }
                LOG("[autotest] practice done, failed={}\n", failed);
                exit(failed ? 1 : 0);
            }
            // 测试钩子：KYS_AUTOTEST_SEXUAL 回归武功/秘籍性别门禁（2026-12-03）。用 0.zip 模板，无需进战斗。
            // 规则：门派武功=所属门派 sect.性别限制（少林 0 男 / 峨嵋 1 女），无性（2）两派皆拒；
            //      自宫秘籍（#78 辟邪 / #93 葵花）仅男可修；learnMagic 对性别不符返回 -4
            if (getenv("KYS_AUTOTEST_SEXUAL"))
            {
                auto save = Save::getInstance();
                auto r = save->getRole(0);
                int failed = 0;
                auto check = [&](const char* name, bool ok)
                {
                    LOG("[autotest] sexual {} {}\n", ok ? "PASS" : "FAIL", name);
                    if (!ok) { failed++; }
                };
                auto sect0 = save->getSect(0), sect6 = save->getSect(6);
                check("sect 0 shaolin male-only", sect0 && sect0->NeedSexual == 0);
                check("sect 6 emei female-only", sect6 && sect6->NeedSexual == 1);
                int male_magic = -1, female_magic = -1;
                for (int s : {0, 6})
                {
                    for (int k = 0; k < SECT_MAGIC_SLOTS && (s == 0 ? male_magic : female_magic) < 0; k++)
                    {
                        if (auto m = save->getMagic(save->getSect(s)->Magics[k]); m && m->ID > 0) { (s == 0 ? male_magic : female_magic) = m->ID; }
                    }
                }
                check("found a shaolin magic and an emei magic", male_magic > 0 && female_magic > 0);
                int orig = r->Sexual;
                r->Sexual = 0;
                check("male can learn shaolin", r->canLearnMagicBySexual(male_magic));
                check("male cannot learn emei", !r->canLearnMagicBySexual(female_magic));
                check("male can practice biexe", r->canPracticeBySexual(save->getItem(78)) && r->canPracticeBySexual(save->getItem(93)));
                r->Sexual = 1;
                check("female cannot learn shaolin", !r->canLearnMagicBySexual(male_magic));
                check("female can learn emei", r->canLearnMagicBySexual(female_magic));
                check("female cannot practice castrate books", !r->canPracticeBySexual(save->getItem(78)) && !r->canPracticeBySexual(save->getItem(93)));
                check("female cannot use biexe item", !r->canUseItem(save->getItem(78)));
                r->Sexual = 2;
                check("neuter cannot learn shaolin nor emei", !r->canLearnMagicBySexual(male_magic) && !r->canLearnMagicBySexual(female_magic));
                check("neuter cannot practice castrate books again", !r->canPracticeBySexual(save->getItem(93)));
                check("unrestricted magic still learnable by all", r->canLearnMagicBySexual(save->getMagic(1)));
                // 武功级限制（2026-12-06）：门派不限性别的门派武功可单门设限；与门派级限制叠加，都须满足。
                // 借 175 玉女心经（古墓派，门派不限）临时改 NeedSexual / Sect 验证后恢复，不依赖模板里它的当前值
                auto sect5 = save->getSect(5);
                auto m175 = save->getMagic(175);
                check("gumu sect unrestricted and 175 is a gumu magic", sect5 && sect5->NeedSexual < 0 && m175 && m175->Sect == 5);
                if (sect5 && m175)
                {
                    int orig_need = m175->NeedSexual, orig_sect = m175->Sect;
                    m175->NeedSexual = 1;
                    r->Sexual = 0;
                    check("male cannot learn magic with magic-level female-only", !r->canLearnMagicBySexual(m175));
                    r->Sexual = 1;
                    check("female can learn magic with magic-level female-only", r->canLearnMagicBySexual(m175));
                    r->Sexual = 2;
                    check("neuter cannot learn magic with magic-level female-only", !r->canLearnMagicBySexual(m175));
                    m175->NeedSexual = 0;
                    r->Sexual = 0;
                    check("male can learn magic with magic-level male-only", r->canLearnMagicBySexual(m175));
                    r->Sexual = 1;
                    check("female cannot learn magic with magic-level male-only", !r->canLearnMagicBySexual(m175));
                    m175->Sect = 0;    // 叠加：门派级限制仍生效，不会被武功级反向打开
                    check("sect-level male-only still applies on top of magic-level female-only", !r->canLearnMagicBySexual(m175));
                    m175->NeedSexual = -1;
                    check("magic-level unrestricted falls back to sect restriction", !r->canLearnMagicBySexual(m175));
                    m175->Sect = orig_sect;
                    m175->NeedSexual = orig_need;
                }
                // 原版峨嵋弟子 141-150 的性别字段修正为女后（2026-12-06，头像本就是女相），她们所会的峨嵋武功须可用
                if (auto d141 = save->getRole(141); d141 && d141->SectID == 6)
                {
                    bool usable = true;
                    for (int k = 0; k < ROLE_MAGIC_COUNT; k++)
                    {
                        if (d141->MagicID[k] > 0 && !d141->canLearnMagicBySexual(d141->MagicID[k])) { usable = false; }
                    }
                    check("emei disciples are female and can use their sect magics", d141->Sexual == 1 && usable);
                }
                int slot = -1;
                for (int k = 0; k < ROLE_MAGIC_COUNT && slot < 0; k++) { if (r->MagicID[k] <= 0) { slot = k; } }
                r->Sexual = 1;
                check("learnMagic returns -4 for shaolin as female", r->learnMagic(male_magic) == -4);
                check("learnMagic did not consume a slot", slot < 0 || r->MagicID[slot] <= 0);
                r->Sexual = orig;
                LOG("[autotest] sexual done, failed={}\n", failed);
                exit(failed ? 1 : 0);
            }
            // 测试钩子：KYS_AUTOTEST_PET 回归收服野怪（2026-12-11）。只读、不存盘；须配 KYS_AUTOTEST_LOAD=0（模板含四只宠物行）。
            // 六组：宠物行与装备限制列 / 装备限制矩阵 / 收服资格 / 入队重置 / 回家号段分流 / 放生卸装备
            if (getenv("KYS_AUTOTEST_PET"))
            {
                auto save = Save::getInstance();
                auto event = Event::getInstance();
                auto player = save->getRole(0);
                int failed = 0;
                auto check = [&](const char* name, bool ok)
                {
                    LOG("[autotest] pet {} {}\n", ok ? "PASS" : "FAIL", name);
                    if (!ok) { failed++; }
                };
                Role* pets[4] = { save->getRole(1215), save->getRole(1216), save->getRole(1217), save->getRole(1218) };
                check("pet roles 1215-1218 exist", pets[0] && pets[1] && pets[2] && pets[3]);
                if (pets[0] && pets[1] && pets[2] && pets[3])
                {
                    //主角蛤蟆功等级索引（-1 = 未学）：写进第 1 个武功槽；0 号武功是普通攻擊，不算"会蛤蟆功"
                    auto set_frog = [&](int level_index)
                    {
                        player->MagicID[0] = level_index < 0 ? 0 : 22;
                        player->MagicLevel[0] = level_index < 0 ? 0 : level_index * 100;
                    };
                    for (int i = 1; i < TEAMMATE_COUNT; i++) { save->Team[i] = -1; }

                    check("equip limit column: 0 / 2 / 3 / -1", pets[0]->EquipLimit == 0 && pets[1]->EquipLimit == 2 && pets[2]->EquipLimit == 3 && pets[3]->EquipLimit == -1);
                    int restricted = 0;
                    for (auto r : save->getRoles()) { if (r->ID < 1000 && r->EquipLimit != -1) { restricted++; } }
                    check("no original role is restricted", restricted == 0);
                    check("isPet: 1215-1218 only", pets[0]->isPet() && pets[3]->isPet() && !player->isPet() && !Role::isPetId(1214) && !Role::isPetId(1219));

                    //装备限制矩阵：临时物品（不走存档），显式关掉秘籍的其它门槛
                    Item weapon{}, armor{}, book{}, drug{};
                    auto init_item = [](Item& i, int type) { i.ID = 9900 + type; i.ItemType = type; i.User = -1; i.OnlySuitableRole = -1; i.NeedMPType = -1; };
                    init_item(weapon, 1); weapon.EquipType = 0;
                    init_item(armor, 1); armor.EquipType = 1;
                    init_item(book, 2); book.NeedExp = -1;    //非属性型秘籍
                    init_item(drug, 3);
                    Item* items[4] = { &weapon, &armor, &book, &drug };
                    const char* item_names[4] = { "weapon", "armor", "book", "drug" };
                    const bool expect[4][4] = { { false, false, false, true }, { false, true, false, true }, { true, true, false, true }, { true, true, true, true } };
                    int matrix_bad = 0;
                    for (int p = 0; p < 4; p++)
                    {
                        for (int k = 0; k < 4; k++)
                        {
                            bool got = pets[p]->canUseItem(items[k]);
                            if (got != expect[p][k]) { LOG("[autotest] pet matrix: pet {} item {} -> {}\n", pets[p]->ID, item_names[k], got); matrix_bad++; }
                        }
                    }
                    check("equip limit matrix (4 pets x weapon/armor/book/drug)", matrix_bad == 0);

                    //收服资格：阵号 x 蛤蟆功等级（边界两侧），外加非明雷阵号
                    struct Case { int battle, frog, want; };
                    const Case cases[] = {
                        { 61, -1, -1 }, { 61, 0, 1215 }, { 61, 2, 1215 },
                        { 89, 2, -1 }, { 89, 3, 1216 },
                        { 5, 5, -1 }, { 5, 6, 1217 }, { 6, 9, 1217 },
                        { 66, 8, -1 }, { 66, 9, 1218 },
                        { 70, 9, -1 },
                    };
                    int cand_bad = 0;
                    for (auto c : cases)
                    {
                        set_frog(c.frog);
                        int got = event->petRecruitCandidate(c.battle);
                        if (got != c.want) { LOG("[autotest] pet candidate: battle {} frog {} -> {} want {}\n", c.battle, c.frog, got, c.want); cand_bad++; }
                    }
                    check("recruit candidate vs frog magic level (11 cases)", cand_bad == 0);
                    set_frog(9);
                    for (int i = 1; i < TEAMMATE_COUNT; i++) { save->Team[i] = i; }
                    check("full team blocks recruiting", event->petRecruitCandidate(61) == -1);
                    for (int i = 1; i < TEAMMATE_COUNT; i++) { save->Team[i] = -1; }
                    save->Team[1] = 1216;
                    check("existing pet blocks recruiting", event->petRecruitCandidate(61) == -1);
                    save->Team[1] = -1;

                    //入队重置：跑 200 次，每次先弄脏
                    auto spider = pets[0];
                    int reset_bad = 0;
                    for (int n = 0; n < 200; n++)
                    {
                        spider->Level = 5; spider->Exp = 300; spider->Hurt = 10; spider->Equip0 = 111;
                        spider->resetAsNewPet();
                        bool ok = spider->Level == 1 && spider->Exp == 0 && spider->Hurt == 0 && spider->HP == spider->MaxHP && spider->MP == spider->MaxMP
                            && spider->MaxHP >= 25 && spider->MaxHP <= 50 && spider->MaxMP >= 25 && spider->MaxMP <= 50
                            && spider->IncLife >= 1 && spider->IncLife <= 10 && spider->Attack >= 25 && spider->Attack <= 30
                            && spider->Speed >= 25 && spider->Speed <= 30 && spider->Defence >= 25 && spider->Defence <= 30
                            && spider->IQ >= 1 && spider->IQ <= 100 && spider->Equip0 == -1 && spider->Equip1 == -1 && spider->PracticeItem == -1
                            && spider->MagicID[0] == 76 && spider->MagicLevel[0] == 0
                            && spider->EquipMagic[0] == 76 && spider->EquipMagic[1] == 76 && spider->EquipMagic[2] == 76 && spider->EquipMagic[3] == 76;
                        if (!ok) { reset_bad++; }
                    }
                    check("resetAsNewPet x200: level 1, stats in range, clean, magic 76 equipped", reset_bad == 0);

                    //回家号段分流（七美与宠物的对话号≥6000，原先会被当成用物品）
                    int role_id = -123;
                    check("home chat 5500 / 6201 / 6215", Event::homeEventKind(5500, -1, role_id) == Event::HomeEventChat && role_id == 500
                        && Event::homeEventKind(6201, -1, role_id) == Event::HomeEventChat && role_id == 1201
                        && Event::homeEventKind(6215, -1, role_id) == Event::HomeEventChat && role_id == 1215);
                    check("home item 6500 / 7215", Event::homeEventKind(6500, 200, role_id) == Event::HomeEventItem && role_id == 500
                        && Event::homeEventKind(7215, 200, role_id) == Event::HomeEventItem && role_id == 1215);
                    check("4999 / 8000 are not home events", Event::homeEventKind(4999, -1, role_id) == Event::HomeEventNone
                        && Event::homeEventKind(8000, -1, role_id) == Event::HomeEventNone);

                    //放生卸装备：111 凝碧劍（武器）、123 鱷皮護甲（防具）、39 紫霞秘笈（秘籍）
                    save->Team[1] = 1217;
                    pets[2]->Equip0 = 111; save->getItem(111)->User = 1217;
                    pets[2]->Equip1 = 123; save->getItem(123)->User = 1217;
                    pets[2]->PracticeItem = 39; save->getItem(39)->User = 1217;
                    event->leaveTeam(1217);
                    check("release unequips weapon/armor/book and frees items", pets[2]->Equip0 == -1 && pets[2]->Equip1 == -1 && pets[2]->PracticeItem == -1
                        && save->getItem(111)->User == -1 && save->getItem(123)->User == -1 && save->getItem(39)->User == -1);
                    check("released pet left the team", !event->inTeam(1217));
                    save->Team[1] = 1215; save->Team[2] = 1218;
                    pets[3]->Equip0 = 111; save->getItem(111)->User = 1218;
                    event->allLeave();
                    check("allLeave releases pets too", pets[3]->Equip0 == -1 && save->getItem(111)->User == -1
                        && !event->inTeam(1215) && !event->inTeam(1218));

                    //巨蟒化形：25 级以下不化；到 25 级换人形头像、战斗帧缓存失效、仍是宠物；再调不重复；人形战斗包要在
                    auto python = pets[3];
                    python->HeadID = Role::PYTHON_HEAD; python->FightFrame[0] = 8; python->Level = Role::PYTHON_HUMAN_LEVEL - 1;
                    check("python: below level 25 does not transform",
                        !python->tryPythonTransform() && python->HeadID == Role::PYTHON_HEAD && python->FightFrame[0] == 8);
                    python->Level = Role::PYTHON_HUMAN_LEVEL;
                    check("python: at level 25 transforms (head 98 -> 998, fight frame cache reset)",
                        python->tryPythonTransform() && python->HeadID == Role::PYTHON_HUMAN_HEAD && python->FightFrame[0] == -1);
                    check("python: human form is still a pet, transform is idempotent",
                        python->isPet() && python->isPythonHumanForm() && !python->tryPythonTransform());
                    auto human_pack = TextureManager::getInstance()->getTextureGroup("fight/fight998");
                    check("python: human fight pack fight998 exists", human_pack->getTextureCount() > 0
                        && !human_pack->getFileContent("fightframe.txt").empty());
                    python->resetAsNewPet();
                    check("python: re-recruit after release resets to snake form", python->HeadID == Role::PYTHON_HEAD && python->Level == 1 && python->FightFrame[0] == -1);
                }
                LOG("[autotest] pet done, failed={}\n", failed);
                exit(failed ? 1 : 0);
            }
            // 图号 -1 = 不进子场景，直接在大地图存档位置开跑（回归主角大地图行走图，如女主帧号组）
            if (map != -1)
            {
                MainScene::getInstance()->forceEnterSubScene(map, x, y);
            }
            else if (has_xy)
            {
                //图号 -1 且显式给了坐标：把主角放到大地图 (x,y)（回归大地图 NPC / 明雷）；没给坐标保持原行为
                MainScene::getInstance()->setManPosition(x, y);
            }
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
