#include "SubScene.h"
#include "Audio.h"
#include "BattleScene.h"
#include "Console.h"
#include "DayNightSystem.h"
#include "Event.h"
#include "Fade.h"
#include "Font.h"
#include "MainScene.h"
#include "ParticleExample.h"
#include "PotConv.h"
#include "Random.h"
#include "Timer.h"
#include "UI.h"
#include "Weather.h"
#include "strfunc.h"
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <format>

SubScene::SubScene()
{
    full_window_ = 1;
    COORD_COUNT = SUBMAP_COORD_COUNT;
    // 内景不画云。
    //cloud_group_ = std::make_shared<CloudGroup>();
    //cloud_group_->init(2, COORD_COUNT * TILE_W * 2, COORD_COUNT * TILE_H * 2);
    //addChild(cloud_group_);
}

SubScene::SubScene(int id) :
    SubScene()
{
    setID(id);
}

SubScene::~SubScene()
{
}

void SubScene::setID(int id)
{
    submap_id_ = id;
    submap_info_ = Save::getInstance()->getSubMapInfo(submap_id_);
    if (submap_info_ == nullptr)
    {
        setExit(true);
        return;
    }
    //submap_info_->ID = submap_id_;    //这句是修正存档中可能存在的错误
    exit_music_ = submap_info_->ExitMusic;
    Audio::getInstance()->playMusic(submap_info_->EntranceMusic);
    LOG("Sub Scene {}, {}\n", submap_id_, submap_info_->Name);
}

void SubScene::draw()
{
    Color ambient_color{ 255, 255, 255, 255 };
    //int k = 0;
    struct DrawInfo
    {
        int i;
        Point p;
    };

    //std::map<int, DrawInfo> map;

    Engine::getInstance()->setRenderTarget("scene");
    Engine::getInstance()->fillColor({ 0, 0, 0, 255 }, 0, 0, render_center_x_ * 2, render_center_y_ * 2);

    int cull_x = view_x_, cull_y = view_y_;
    if (walking_)
    {
        cull_x += int(std::lround((walk_to_.x - view_x_) * walk_progress_));
        cull_y += int(std::lround((walk_to_.y - view_y_) * walk_progress_));
    }
    //Timer t0;
    //一整块地面
    //如果没有创建地面，那么这个值是空，即使用之前的画法
    auto earth_texture = Engine::getInstance()->getTexture("searth");
    if (earth_texture)
    {
        auto p = getPositionOnWholeEarth(view_x_, view_y_);
        if (walking_)
        {
            auto offset = getWalkOffset();
            p.x -= offset.x;
            p.y -= offset.y;
        }
        int w = render_center_x_ * 2;
        int h = render_center_y_ * 2;
        //获取的是中心位置，如贴图应减掉屏幕尺寸的一半
        Rect rect0 = { p.x - render_center_x_, p.y - render_center_y_, w, h }, rect1 = { 0, 0, w, h };
        int left = std::max(0, rect0.x), top = std::max(0, rect0.y);
        int right = std::min(earth_texture->w, rect0.x + w);
        int bottom = std::min(earth_texture->h, rect0.y + h);
        rect1 = { left - rect0.x, top - rect0.y, std::max(0, right - left), std::max(0, bottom - top) };
        rect0 = { left, top, rect1.w, rect1.h };
        std::vector<Color> cv(4, ambient_color);
        if (rect0.w > 0 && rect0.h > 0) { Engine::getInstance()->renderTextureLight(earth_texture, &rect0, &rect1, cv, { 0.25f, 0, 0, 0 }); }
    }
    else
    {
        //#ifndef _DEBUG
        for (int sum = -view_sum_region_; sum <= view_sum_region_ + 15; sum++)
        {
            for (int i = -view_width_region_; i <= view_width_region_; i++)
            {
                int ix = cull_x + i + (sum / 2);
                int iy = cull_y - i + (sum - sum / 2);
                auto p = getWalkingPositionOnRender(ix, iy, view_x_, view_y_);
                p.x += x_;
                p.y += y_;
                if (!isOutLine(ix, iy))
                {
                    int h = submap_info_->BuildingHeight(ix, iy);
                    int num = submap_info_->Earth(ix, iy) / 2;
                    //低高度地面
                    if (num > 0 && h <= 2)
                    {
                        if (earth_texture == nullptr)
                        {
                            TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y, { ambient_color });
                        }
                        else
                        {
                            auto tex = TextureManager::getInstance()->getTexture("smap", num);
                            //用大图画时的闪烁地面
                            if (tex->count > 1)
                            {
                                TextureManager::getInstance()->renderTexture(tex, p.x, p.y, { ambient_color });
                            }
                        }
                    }
                }
            }
        }
        //#endif
    }
    std::vector<Color> color_v(4, ambient_color);
    auto lamp = getWalkingPositionOnRender(man_x_, man_y_, view_x_, view_y_);
    double lamp_height = submap_info_->BuildingHeight(man_x_, man_y_);
    if (walking_)
    {
        auto offset = getWalkingManOffset();
        lamp.x += offset.x;
        lamp.y += offset.y;
        lamp_height += (submap_info_->BuildingHeight(walk_to_.x, walk_to_.y) - lamp_height) * walk_progress_;
    }
    lamp.x += x_;
    lamp.y += y_ - int(std::lround(lamp_height * (TILE_W / 18))) - TILE_H * 3;
    std::vector<float> brighness_v = { 0.5f, 0, 0, 0 };
    //color_v[0] = { 128, 128, 128, 255 };
    //color_v[1] = { 192, 192, 192, 255 };
    //color_v[3] = { 192, 192, 192, 255 };
    double visual_x = man_x_ + (walking_ ? (walk_to_.x - man_x_) * walk_progress_ : 0);
    double visual_y = man_y_ + (walking_ ? (walk_to_.y - man_y_) * walk_progress_ : 0);
    double man_depth = (visual_x + visual_y) * 1024 + visual_x;
    bool man_drawn = false;
    auto draw_man = [&]()
    {
        auto p = getWalkingPositionOnRender(man_x_, man_y_, view_x_, view_y_);
        double height = submap_info_->BuildingHeight(man_x_, man_y_);
        if (walking_)
        {
            auto offset = getWalkingManOffset();
            p.x += offset.x;
            p.y += offset.y;
            height += (submap_info_->BuildingHeight(walk_to_.x, walk_to_.y) - height) * walk_progress_;
        }
        man_pic_ = force_man_pic_ == -1 ? calManPic() : force_man_pic_;
        TextureManager::getInstance()->renderTexture("smap", man_pic_, p.x + x_, p.y + y_ - int(std::lround(height * (TILE_W / 18))),
            { { 255, 255, 255, 255 }, 255, 1, 1, 0, 0, color_v, brighness_v });
    };
    for (int sum = -view_sum_region_; sum <= view_sum_region_ + 20; sum++)
    {
        for (int i = -view_width_region_; i <= view_width_region_; i++)
        {
            int ix = cull_x + i + (sum / 2);
            int iy = cull_y - i + (sum - sum / 2);
            auto p = getWalkingPositionOnRender(ix, iy, view_x_, view_y_);
            p.x += x_;
            p.y += y_;
            if (!isOutLine(ix, iy))
            {
                //有高度地面
                //应该是先画，但是也不太对，暂时用大地面图时不画
                int rate = TILE_W / 18;                           //高清模式要乘以倍率
                int h0 = submap_info_->BuildingHeight(ix, iy);    //高清模式要乘以倍率
                int h = h0 * rate;
                int num = submap_info_->Earth(ix, iy) / 2;
                if (num > 0 && (!earth_texture || (earth_texture && h0 > 2 && rate == 1)))    //判断有点复杂，暂时先这样，高清模式下有高度的地面才画小图
                {
                    TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y, { ambient_color });
                }
                //鼠标位置
                if (ix == cursor_x_ && iy == cursor_y_)
                {
                    TextureManager::getInstance()->renderTexture("mmap", 1, p.x, p.y - h, { { 255, 255, 255, 255 }, 128 });
                }
                double tile_depth = (ix + iy) * 1024 + ix;
                if (!man_drawn && tile_depth > man_depth)
                {
                    draw_man();
                    man_drawn = true;
                }
                //建筑和主角
                num = submap_info_->Building(ix, iy) / 2;
                if (num > 0)
                {
                    std::vector<float> building_brightness = Scene::isWallTile(num) ? std::vector<float>{} : brighness_v;
                    auto building_colors = color_v;
                    if (Scene::isWallTile(num))
                    {
                        auto wall_at = [&](int x, int y)
                        {
                            return !isOutLine(x, y) && Scene::isWallTile(submap_info_->Building(x, y) / 2);
                        };
                        int along_x = int(wall_at(ix - 1, iy)) + int(wall_at(ix + 1, iy));
                        int along_y = int(wall_at(ix, iy - 1)) + int(wall_at(ix, iy + 1));
                        bool x_direction = along_x >= along_y;
                        if (along_x == along_y)
                        {
                            x_direction = !(num >= 1410 && num <= 1436) && !(num >= 1816 && num <= 1849);
                        }
                        building_colors = wallLanternColors(num, ix, iy, { p.x, p.y - h }, lamp, x_direction);
                    }
                    TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y - h, { { 255, 255, 255, 255 }, 255, 1, 1, 0, 0, building_colors, building_brightness });
                }
                if (!man_drawn && tile_depth >= man_depth)
                {
                    draw_man();
                    man_drawn = true;
                }
                //事件
                auto event = submap_info_->Event(ix, iy);
                if (event)
                {
                    //回家队友桩（2026-11-24）：有日常站姿走下方 smap 原版站桩（CurrentPic）；
                    //无日常站姿（桩 Index>0）回退该角色战斗站姿 fight/fight{HeadID}，帧号=每向帧数(Index)×face，face 取主角朝向
                    if (event->Event1 >= Event::HOME_EVENT_BEGIN && event->Event1 < Event::HOME_EVENT_END && event->Index > 0)
                    {
                        auto teammate = Save::getInstance()->getRole(event->Event1 - 5000);
                        if (teammate)
                        {
                            int face = towards_ >= 1 && towards_ <= 4 ? towards_ : 1;
                            TextureManager::getInstance()->renderTexture(std::format("fight/fight{:03}", teammate->HeadID),
                                event->Index * face, p.x, p.y - h, { { 255, 255, 255, 255 }, 255, 1, 1, 0, 0, color_v, brighness_v });
                        }
                    }
                    num = submap_info_->Event(ix, iy)->CurrentPic / 2;
                    //map[calBlockTurn(i1, i2, 2)] = s;
                    if (num > 0)
                    {
                        TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y - h, { { 255, 255, 255, 255 }, 255, 1, 1, 0, 0, color_v, brighness_v });
                    }
                }
                //装饰
                num = submap_info_->Decoration(ix, iy) / 2;
                if (num > 0)
                {
                    TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y - submap_info_->DecorationHeight(ix, iy) * rate, { { 255, 255, 255, 255 }, 255, 1, 1, 0, 0, color_v, brighness_v });
                }
            }
            //k++;
        }
    }
    if (!man_drawn) { draw_man(); }
    renderLanternScene(lamp);
    //LOG("%g\n", t0.getElapsedTime());
}

void SubScene::dealEvent(EngineEvent& e)
{
    auto engine = Engine::getInstance();
    updateWalking();
    if (!walking_ && (!walkingDuration() || arrival_pending_))
    {
        arrival_pending_ = false;
        if (checkArrival() && walkingDuration()) { return; }
    }
    if (!walking_ && way_que_.empty() && mouse_event_x_ >= 0)
    {
        auto target = Point{ mouse_event_x_, mouse_event_y_ };
        setMouseEventPoint(-1, -1);
        if (calDistance(man_x_, man_y_, target.x, target.y) == 1)
        {
            towards_ = calTowards(man_x_, man_y_, target.x, target.y);
            checkEvent1(man_x_, man_y_, towards_);
        }
        walk_next_started_ = -1;
    }
    int x = man_x_, y = man_y_;
    // Tab激活控制台
    if (e.type == EVENT_KEY_UP && e.key.key == K_TAB
        || (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_BACK))
    {
        //Event::getInstance()->tryBattle(1, 0);
        stopWalking();
        Console c;
    }
    if ((e.type == EVENT_KEY_UP && e.key.key == K_ESCAPE)
        || (e.type == EVENT_MOUSE_BUTTON_UP && e.button.button == BUTTON_RIGHT)
        //|| (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_START)
        || engine->gameControllerGetButton(GAMEPAD_BUTTON_START))
    {
        stopWalking();
        UI::getInstance()->run();
        auto item = UI::getInstance()->getUsedItem();
        if (item && item->ItemType == 0)
        {
            if (checkEvent2(man_x_, man_y_, towards_, item->ID))
            {
                step_ = 0;
            }
        }
    }

    //键盘走路部分，检测4个方向键
    if (!walking_ && (walkingDuration() || engine->getTicks() - pre_pressed_ticks_ > key_walk_delay_))
    {
        int64_t pressed = 0;
        pre_pressed_ticks_ = engine->getTicks();
        auto axis_x = engine->gameControllerGetAxis(GAMEPAD_AXIS_LEFTX);
        auto axis_y = engine->gameControllerGetAxis(GAMEPAD_AXIS_LEFTY);
        if (abs(axis_x) < 10000) { axis_x = 0; }
        if (abs(axis_y) < 10000) { axis_y = 0; }
        if (axis_x != 0 || axis_y != 0)
        {
            Pointf axis{ float(axis_x), float(axis_y) };
            auto to = realTowardsToFaceTowards(axis);
            if (to == Towards_LeftUp) { pressed = K_LEFT; }
            if (to == Towards_LeftDown) { pressed = K_DOWN; }
            if (to == Towards_RightDown) { pressed = K_RIGHT; }
            if (to == Towards_RightUp) { pressed = K_UP; }
        }
        if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_LEFT)) { pressed = K_LEFT; }
        if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_DOWN)) { pressed = K_DOWN; }
        if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_RIGHT)) { pressed = K_RIGHT; }
        if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_UP)) { pressed = K_UP; }
        if (engine->checkKeyPress(K_A)) { pressed = K_LEFT; }
        if (engine->checkKeyPress(K_S)) { pressed = K_DOWN; }
        if (engine->checkKeyPress(K_D)) { pressed = K_RIGHT; }
        if (engine->checkKeyPress(K_W)) { pressed = K_UP; }

        for (auto i = int(K_RIGHT); i <= int(K_UP); i++)
        {
            if (i != pre_pressed_ && Engine::getInstance()->checkKeyPress(i))
            {
                pressed = i;
            }
        }
        if (pressed == 0 && Engine::getInstance()->checkKeyPress(pre_pressed_))
        {
            pressed = pre_pressed_;
        }
        pre_pressed_ = pressed;

        if (pressed)
        {
            way_que_.clear();
            setMouseEventPoint(-1, -1);
            if (walkingDuration() || total_step_ < 1 || total_step_ >= first_step_delay_)
            {
                changeTowardsByKey(pressed);
                getTowardsPosition(man_x_, man_y_, towards_, &x, &y);
                tryWalk(x, y);
            }
            total_step_++;
        }
        else
        {
            if (rest_time_ > 2) { total_step_ = 0; }
        }
        if (!way_que_.empty())
        {
            Point p = way_que_.back();
            x = p.x;
            y = p.y;
            if (calDistance(man_x_, man_y_, x, y) <= 1)
            {
                auto tw = calTowards(man_x_, man_y_, x, y);
                if (tw != Towards_None)
                {
                    towards_ = tw;
                }
                tryWalk(x, y);
                way_que_.pop_back();
                if (!walking_ && way_que_.empty() && mouse_event_x_ >= 0 && mouse_event_y_ >= 0)
                {
                    auto tw = calTowards(man_x_, man_y_, mouse_event_x_, mouse_event_y_);
                    if (tw != Towards_None)
                    {
                        towards_ = tw;
                    }
                    checkEvent1(man_x_, man_y_, towards_);
                    setMouseEventPoint(-1, -1);
                }
            }
            else
            {
                way_que_.clear();
            }
            //if (isExit(x, y)) { way_que_.clear(); }
        }
    }
    //检查触发剧情事件
    if ((e.type == EVENT_KEY_UP && (e.key.key == K_RETURN || e.key.key == K_SPACE))
        || (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_SOUTH))
    {
        stopWalking();
        if (checkEvent1(man_x_, man_y_, towards_))
        {
            //clearEvent(e);
            step_ = 0;
        }
    }

    int cursor_mx, cursor_my;
    engine->getMouseStateInStartWindow(cursor_mx, cursor_my);
    auto cursor = getWalkingMousePosition(cursor_mx, cursor_my, view_x_, view_y_);
    cursor_x_ = cursor.x;
    cursor_y_ = cursor.y;

    //鼠标寻路
    if (e.type == EVENT_MOUSE_BUTTON_UP && e.button.button == BUTTON_LEFT)
    {
        setMouseEventPoint(-1, -1);
        int mx, my;
        Engine::getInstance()->getMouseStateInStartWindow(mx, my);
        Point p = getWalkingMousePosition(mx, my, view_x_, view_y_);
        x = walking_ ? walk_to_.x : man_x_;
        y = walking_ ? walk_to_.y : man_y_;
        way_que_.clear();
        if (isCannotPassEvent(p.x, p.y))    //存在事件点则仅会走到倒数第二格
        {
            FindWay(x, y, p.x, p.y);
            if (way_que_.size() >= 1)
            {
                way_que_ = std::vector<Point>(way_que_.begin() + 1, way_que_.end());
                setMouseEventPoint(p.x, p.y);
            }
        }
        else if (isCanPassEvent1(p.x, p.y) && calDistance(p.x, p.y, x, y) == 1)    //身边的特殊事件点，仅用于硝石
        {
            FindWay(x, y, x, y);
            setMouseEventPoint(p.x, p.y);
        }
        else if (canWalk(p.x, p.y) /* && !isOutScreen(p.x, p.y)*/)
        {
            FindWay(x, y, p.x, p.y);
        }
    }
    if (!walking_) { walk_next_started_ = -1; }
}

void SubScene::backRun()
{
    rest_time_++;
    //停止走动一段时间恢复站立姿势
    if (rest_time_ > 50)
    {
        step_ = 0;
    }
    if (current_frame_ % int(200 / RunNode::getRefreshInterval()) == 0)
    {
        for (int i = 0; i < SUBMAP_EVENT_COUNT; i++)
        {
            auto e = submap_info_->Event(i);
            if (e->BeginPic < e->EndPic)
            {
                e->CurrentPic++;
                if (e->CurrentPic > e->EndPic)
                {
                    e->CurrentPic = e->BeginPic;
                }
            }
        }
    }
    //LOG("sub scene %d,", current_frame_);
    // 内景不画云。
    //if (cloud_group_)
    //{
    //    cloud_group_->setPositionOnScreen(man_x_, man_y_, render_center_x_, render_center_y_);
    //}
}

void SubScene::onEntrance()
{
    calViewRegion();
    towards_ = MainScene::getInstance()->towards_;

    // 测试钩子（2026-12-14）：KYS_AUTOTEST_USEITEM=<物品号>:<x>,<y> 时，进图后不走物品栏，
    // 直接把主角朝向转向目标格并调 checkEvent2，等价于玩家按 ESC / 鼠标右键开物品栏、
    // 选中一个 ItemType 为 0 的物品使用后引擎做的事（见本文件 dealEvent 的
    // EVENT_KEY_UP(K_ESCAPE) / BUTTON_RIGHT 分支）。主角必须站在目标格上下左右相邻的一格；
    // 不相邻、或物品不在背包里 / ItemType 不是 0，就 LOG 说明原因并以退出码 2 结束。
    // 事件跑完后设 KYS_AUTOTEST_USEITEM_SAVE 时存 99 号档并 LOG，最后 exit(0)。
    // （不设这两个环境变量时零行为；主角位置由
    // KYS_AUTOTEST_LOAD=<档>:<图>:<x>,<y> 决定，必须配合使用。）
    if (const char* useitem_env = std::getenv("KYS_AUTOTEST_USEITEM"))
    {
        int item_id = -1, tx = -1, ty = -1;
        if (sscanf(useitem_env, "%d:%d,%d", &item_id, &tx, &ty) != 3)
        {
            LOG("[autotest] useitem bad spec {} (want <item>:<x>,<y>)\n", useitem_env);
            std::exit(2);
        }
        // 真实路径的两道前置检查（src/SubScene.cpp:310-316：item 非空且 item->ItemType == 0
        // 才调 checkEvent2）。少一道就会与玩家所见不符：物品不在背包里时脚本照样跑
        // （AddItemWithoutHint 找不到那一叠会新开一格把数量写成 -1）； ItemType 被改离 0 时
        // 玩家用不了它，靠这个钩子做的回归却照样通过。物品号 <= 0 也要拦：-1 能通过 sscanf，
        // checkEvent2 收到 -1 会走成对话事件 E1。
        Item* use_item = (item_id > 0) ? Save::getInstance()->getItem(item_id) : nullptr;
        if (!use_item || use_item->ItemType != 0
            || !Event::getInstance()->haveItemBool(item_id))
        {
            auto why = std::format("item={} 不可用（背包里没有 / ItemType 不是 0 / 物品号 <= 0）", item_id);
            LOG("[autotest] useitem skipped: {}\n", why);
            std::exit(2);
        }
        int tw = calTowards(man_x_, man_y_, tx, ty);
        // 目标格是不是真在这四个朝向上：calTowards 只分四个对角象限，斜角格、远格都会给出
        // 一个「看着对」的朝向（例：主角 (19,23)、目标 (20,23) 得 Towards_RightDown=1，
        // getTowardsPosition 才落到 (20,23)）。用 getTowardsPosition 反算回来的格子校验；
        // 目标格就是主角自己站的那一格时 calTowards 返回 Towards_None，getTowardsPosition
        // 遇 None 不改 fx/fy，反算校验会放行并让 checkEvent 走 Event3 那一支（在聖堂站在
        // 槽 4/5 或 6-10 上就会把结局事件 1015/1016 直接触发掉），所以 None 单独判掉。
        int fx = man_x_, fy = man_y_;
        getTowardsPosition(man_x_, man_y_, tw, &fx, &fy);
        auto head = std::format("item={} at ({},{}) man=({},{}) towards={} facing=({},{})",
                                item_id, tx, ty, man_x_, man_y_, tw, fx, fy);
        LOG("[autotest] useitem {}\n", head);
        if (tw == Towards_None || fx != tx || fy != ty)
        {
            auto skip = std::format("({},{}) 不是 ({},{}) 的上下左右相邻格", tx, ty, man_x_, man_y_);
            LOG("[autotest] useitem skipped: {}\n", skip);
            std::exit(2);
        }
        towards_ = tw;
        bool fired = checkEvent2(man_x_, man_y_, towards_, item_id);
        auto tail = std::format("{} item={} at ({},{})",
                                fired ? "triggered" : "no E2 event", item_id, tx, ty);
        LOG("[autotest] useitem {}\n", tail);
        if (std::getenv("KYS_AUTOTEST_USEITEM_SAVE"))
        {
            Save::getInstance()->save(99);
            LOG("[autotest] useitem saved to 99\n");
        }
        std::exit(0);
    }

    // 回家队友系统（2026-11-24）：小蝦米居（图70；图0是胡斐居，勿混淆）队友下队在场（运行态，不落存档）
    if (submap_info_->ID == 70)
    {
        placeTeammatesAtHome();
        // 测试钩子：设 KYS_AUTOTEST_HOME_SAVE 时进家投放后立即存 11 号档并退出，无头回归"队友桩不落盘"
        // （不设零行为；放在最外层——save 内部会撤除后重新投放，放在投放函数内会重入 sqlite 崩溃）
        if (std::getenv("KYS_AUTOTEST_HOME_SAVE"))
        {
            Save::getInstance()->save(11);
            LOG("[home] autotest saved 11 while at home\n");
            std::exit(0);
        }
    }

    for (int i = 0; i < SUBMAP_EVENT_COUNT; i++)
    {
        auto e = submap_info_->Event(i);
        if (e->BeginPic < e->EndPic)
        {
            e->CurrentPic = e->BeginPic + e->PicDelay * 2 % (e->EndPic - e->BeginPic);
        }
    }

    if (force_begin_event_ >= 0)
    {
        Event::getInstance()->callEvent(force_begin_event_, this);
    }
    //setManViewPosition(submap_info_->EntranceX, submap_info_->EntranceY);
    //RunElement::addOnRootTop(MainScene::getInstance()->getWeather());
    addChild(Weather::getInstance());
    //fillEarth();

    //一大块地面的纹理，预先拼好地面，可以减少绘制的次数
    //暂时不使用这种方法，地面的动态效果会消失
    Engine::getInstance()->createRenderedTexture("searth", COORD_COUNT * TILE_W * 2, COORD_COUNT * TILE_H * 2);
    reDrawEarthTexture();
    //Engine::getInstance()->saveTexture(earth_texture, std::format("{}.bmp", submap_id_).c_str());
    //Fade::fadeIn(8);
    auto scene_name = std::make_shared<TextBox>();
    scene_name->setFontSize(24);
    scene_name->setText(submap_info_->Name);
    scene_name->setPosition(Engine::getInstance()->getUIWidth() / 2 - Font::getTextDrawSize(submap_info_->Name) / 2 * 12, 100);
    scene_name->setStayFrame(40);
    addChild(scene_name);
}

void SubScene::onExit()
{
    if (submap_info_->ID == 70)
    {
        removeTeammatesAtHome();
    }
    Audio::getInstance()->playMusic(exit_music_);
}

// ---------------------------------------------------------------------------
// 回家队友系统（2026-11-24）：图0 进图投放 / 出图撤除。运行态改 submap_info_，
// 不写 d1.grp 存档——每次回家重摆，出门即清。E1=5000+编号（对话）、E2=6000+编号（用物品）。
// ---------------------------------------------------------------------------
void SubScene::placeTeammatesAtHome()
{
    auto save = Save::getInstance();
    // 从入口出发螺旋找空地（earth>0、无建筑、第3层无 NPC 指向），且与已放队友保持距离避免叠成一串
    std::vector<std::pair<int, int>> placed;
    auto occluded = [](int x, int y)
    {
        // 高 4 层的墙贴图向上延伸约 1-2 格，会盖住相邻格站的人（实测截图）：
        // 北墙 y=18 → y=19 整排不可见（王語嫣/田伯光 y=19 消失）；西侧 x17-18 纵墙 → x≤22 且 y≥21；
        // 南墙 y=25 → y≥24。shortcut: 按图70 这三面墙硬编码，换家/改地图需重测
        return y <= 19 || (x <= 22 && y >= 21) || y >= 24;
    };
    auto find_spot = [&](int cx, int cy, int& ox, int& oy)
    {
        for (int r = 1; r < 16; r++)
        {
            for (int dx = -r; dx <= r; dx++)
            {
                for (int dy = -r; dy <= r; dy++)
                {
                    if (abs(dx) != r && abs(dy) != r) { continue; }
                    int x = cx + dx, y = cy + dy;
                    if (x < 1 || y < 1 || x >= SUBMAP_COORD_COUNT - 1 || y >= SUBMAP_COORD_COUNT - 1) { continue; }
                    if (submap_info_->Earth(x, y) <= 0) { continue; }
                    if (auto b = submap_info_->Building(x, y); b > 0 && b < 9999) { continue; }
                    if (submap_info_->LayerData(3, x, y) >= 0) { continue; }
                    if (abs(x - man_x_) + abs(y - man_y_) < 2) { continue; }
                    if (occluded(x, y)) { continue; }
                    bool crowded = false;
                    for (auto& [px, py] : placed)
                    {
                        if (abs(x - px) + abs(y - py) < 3) { crowded = true; break; }
                    }
                    if (crowded) { continue; }
                    ox = x; oy = y;
                    return true;
                }
            }
        }
        return false;
    };
    // 锚点取主屋正厅东北侧（图70 入口在院子大门，从入口散开会把人摆到栅栏门口；
    // 正厅仅 x23-28,y20-23 这块不被三面高墙遮挡，模拟 5 名队友在各主角位置下均可放下）
    int cx = 24, cy = 22;
    // 测试钩子：KYS_AUTOTEST_HOME_AT="x,y;x,y" 按序强制落位（跳过遮挡/间距检查），用于逐格探测可见性
    std::vector<std::pair<int, int>> forced;
    if (const char* fa = std::getenv("KYS_AUTOTEST_HOME_AT"))
    {
        for (auto& item : strfunc::splitString(fa, ";"))
        {
            auto c = item.find(',');
            if (c != std::string::npos) { forced.emplace_back(atoi(item.substr(0, c).c_str()), atoi(item.substr(c + 1).c_str())); }
        }
    }
    size_t forced_i = 0;
    for (int t = 0; t < TEAMMATE_COUNT; t++)
    {
        int rid = save->getTeamMateID(t);
        auto role = save->getRole(rid);
        if (!role || rid <= 0) { continue; }    //Team[0]=主角占位，不摆自己
        int x, y;
        if (forced_i < forced.size()) { x = forced[forced_i].first; y = forced[forced_i].second; }
        else if (!find_spot(cx, cy, x, y)) { break; }
        forced_i++;
        // 找空槽
        int slot = -1;
        for (int i = 5; i < SUBMAP_EVENT_COUNT; i++)    // 0-4 避开原版事件
        {
            auto e = submap_info_->Event(i);
            if (e->Event1 == 0 && e->Event2 == 0 && e->CurrentPic == 0)
            {
                slot = i;
                break;
            }
        }
        if (slot < 0) { break; }
        LOG("[home] teammate {} ({}) at slot {} ({},{})\n", rid, role->Name, slot, x, y);
        auto e = submap_info_->Event(slot);
        // 有日常站姿用 smap 原版站桩（CurPic）；无则 -1，绘制层回退该角色战斗站姿 fight/fight{HeadID}。
        // 映射来源：桩 E1 事件 → 脚本 Talk 头像号 → 人物，逐帧视觉鉴定（2026-11-24）。
        // 原版无"通用站桩"：5118=店小二、5396=弟子；程靈素/平一指/虛竹/藍鳳凰/歐陽克 仅有剧情坐姿帧，故缺省
        static constexpr std::pair<int, int> HOME_STAND_PIC[] = {
            {1, 5166}, {9, 5284}, {16, 5286}, {17, 5290}, {26, 6078}, {29, 5944}, {35, 6292},
            {36, 5862}, {37, 6754}, {38, 5152}, {44, 6414}, {45, 6416}, {47, 6374}, {48, 6378},
            {51, 6300}, {53, 6308}, {54, 6818}, {58, 6186}, {59, 6068}, {63, 6120}, {76, 6298} };
        int pic = -1;
        for (auto [r, p] : HOME_STAND_PIC) { if (r == rid) { pic = p; break; } }
        e->setPic(pic);
        // smap 剧情专用帧（田伯光 5944 / 狄雲 6754）在 index.txt 里没登记锚点偏移，渲染时 dx=dy=0 → 图画在格子地面点、
        // 完全错位不可见（2026-11-26"田伯光看不见"根因）。按已登记站桩的规律补：dx≈图宽/2，dy≈图高+2（脚底落在地面点）
        if (pic > 0)
        {
            auto tex = TextureManager::getInstance()->getTexture("smap", pic / 2);
            if (tex)
            {
                tex->load();    // load() 才填 w/h；dx/dy 在组初始化时已定，load 不会重设
                if (tex->dx == 0 && tex->dy == 0)
                {
                    tex->dx = tex->w / 2;
                    tex->dy = tex->h + 2;
                }
            }
        }
        // 战斗站立帧数（仅 pic<0 时绘制层用）：fightframe.txt 为 (style,每向帧数) 对，style 不一定含 0，取首个可用 style 的帧数。
        // 存进桩的闲置 Index 字段——勿写 Role::FightFrame（会污染 BattleScene::readFightFrame 的 style 判定）
        e->Index = 0;
        if (pic < 0)
        {
            auto group = TextureManager::getInstance()->getTextureGroup(std::format("fight/fight{:03}", role->HeadID));
            std::vector<int> frames;
            strfunc::findNumbers(group->getFileContent("fightframe.txt"), &frames);
            for (int k = 0; k + 1 < frames.size(); k += 2)
            {
                if (frames[k + 1] > 0) { e->Index = frames[k + 1]; break; }
            }
        }
        e->CannotWalk = 1;    // 桩格不可走：撞桩转向才能面向队友触发对话，否则会走上格
        e->Event1 = 5000 + rid;
        e->Event2 = role->isPet() ? -1 : 6000 + rid;    //在家不能对宠物使用物品（对话 5000+编号 对宠物是动作描述）
        e->setPosition(x, y, submap_info_);
        submap_info_->EventIndex(x, y) = slot;    // setPosition 是搬移语义（旧索引搬到新位置），空槽须手动登记索引，否则不绘制、不可交互
        placed.emplace_back(x, y);
    }
}

void SubScene::removeTeammatesAtHome(SubMapInfo* info)
{
    if (!info) { return; }
    for (int i = 5; i < SUBMAP_EVENT_COUNT; i++)
    {
        auto e = info->Event(i);
        if (e->Event1 >= Event::HOME_EVENT_BEGIN && e->Event1 < Event::HOME_EVENT_END)
        {
            if (e->X() >= 0 && e->Y() >= 0) { info->LayerData(3, e->X(), e->Y()) = -1; }
            e->Event1 = 0;
            e->Event2 = 0;
            e->CurrentPic = 0;
            e->BeginPic = 0;
            e->EndPic = 0;
            e->CannotWalk = 0;
            e->Index = 0;
            e->setPic(0);
        }
    }
}

void SubScene::onPressedCancel()
{
}

//冗余过多待清理
void SubScene::tryWalk(int x, int y)
{
    if (walking_) { return; }
    if (canWalk(x, y) && !beginWalking(x, y, view_x_, view_y_))
    {
        setManViewPosition(x, y);
    }
    step_++;
    if (step_ >= MAN_PIC_COUNT)
    {
        step_ = 1;
    }
    rest_time_ = 0;
}

bool SubScene::checkEvent(int x, int y, int tw /*= None*/, int item_id /*= -1*/)
{
    getTowardsPosition(man_x_, man_y_, tw, &x, &y);
    int event_index_submap = submap_info_->EventIndex(x, y);
    if (event_index_submap >= 0)
    {
        int id = 0;
        if (tw != Towards_None)
        {
            if (item_id < 0)
            {
                id = submap_info_->Event(x, y)->Event1;
            }
            else
            {
                id = submap_info_->Event(x, y)->Event2;
            }
            if (id > 0)
            {
                step_ = 0;
            }
        }
        else
        {
            id = submap_info_->Event(x, y)->Event3;
        }
        if (id > 0)
        {
            stopWalking();
            return Event::getInstance()->callEvent(id, this, submap_info_->ID, item_id, event_index_submap, x, y);
        }
    }
    return false;
}

bool SubScene::isBuilding(int x, int y)
{
    return submap_info_->Building(x, y) > 0 && submap_info_->Building(x, y) < 9999;
    //if (current_submap_->Building(x, y) >= -2 && current_submap_->Building(x, y) <= 0)
    //{
    //    return false;
    //}
    //else
    //{
    //    return true;
    //}
}

bool SubScene::isWater(int x, int y)
{
    int num = submap_info_->Earth(x, y) / 2;
    if (num >= 179 && num <= 181 || num == 261 || num == 511 || num >= 662 && num <= 665 || num == 674)
    {
        return true;
    }
    return false;
}

//是否是可通过的事件，好像只有硝石使用了
bool SubScene::isCanPassEvent1(int x, int y)
{
    auto e = submap_info_->Event(x, y);
    if (e && !e->CannotWalk && e->Event1 > 0)
    {
        return true;
    }
    return false;
}

bool SubScene::isCannotPassEvent(int x, int y)
{
    auto e = submap_info_->Event(x, y);
    if (e && (e->CannotWalk || isBuilding(x, y)))    //这里加上判断建筑可能是不对
    {
        return true;
    }
    return false;
}

//what is this?
bool SubScene::isFall(int x, int y)
{
    //if (abs(Save::getInstance()->m_SceneMapData[scene_id_].Data[4][x][y] -
    //Save::getInstance()->m_SceneMapData[scene_id_].Data[4][Cx][Cy] > 10))
    //{
    //    true;
    //}
    return false;
}

bool SubScene::isExit(int x, int y)
{
    if (submap_info_->ExitX[0] == x && submap_info_->ExitY[0] == y || submap_info_->ExitX[1] == x && submap_info_->ExitY[1] == y || submap_info_->ExitX[2] == x && submap_info_->ExitY[2] == y)
    {
        setExit(true);
        //Save::getInstance()->InSubMap = 1;
        return true;
    }
    return false;
}

bool SubScene::isJumpSubScene(int x, int y)
{
    if (submap_info_->JumpSubMap >= 0 && man_x_ == submap_info_->JumpX && man_y_ == submap_info_->JumpY)
    {
        int x, y;
        auto new_submap = Save::getInstance()->getSubMapInfo(submap_info_->JumpSubMap);
        if (submap_info_->MainEntranceX1 != 0)
        {
            //若原场景在大地图上有正常入口，则设置人物位置为新场景入口位置
            x = new_submap->EntranceX;
            y = new_submap->EntranceY;
        }
        else
        {
            //若原场景无法从大地图上进入，则设置人物在跳转返回位置
            x = new_submap->JumpReturnX;
            y = new_submap->JumpReturnY;
        }
        forceJumpSubScene(submap_info_->JumpSubMap, x, y);
        return true;
    }
    return false;
}

bool SubScene::isOutScreen(int x, int y)
{
    return (abs(view_x_ - x) >= 2 * view_width_region_ || abs(view_y_ - y) >= view_sum_region_);
}

bool SubScene::canWalk(int x, int y)
{
    bool ret = true;
    if (isOutLine(x, y) || isBuilding(x, y) || isWater(x, y) || isCannotPassEvent(x, y) || isFall(x, y))
    {
        ret = false;
    }
    //if (isCanPassEvent(x, y))
    //{
    //    ret = true;
    //}
    return ret;
}

void SubScene::forceExit()
{
    stopWalking();
    setVisible(false);
    setExit(true);
}

void SubScene::forceJumpSubScene(int submap_id, int x, int y)
{
    stopWalking();
    setID(submap_id);
    setManViewPosition(x, y);
    reDrawEarthTexture();
}

void SubScene::fillEarth()
{
    for (int i1 = 0; i1 < COORD_COUNT; i1++)
    {
        for (int i2 = 0; i2 < COORD_COUNT; i2++)
        {
            if (submap_info_->Earth(i1, i2) <= 0)
            {
                submap_info_->Earth(i1, i2) = 70;
            }
        }
    }
}

void SubScene::reDrawEarthTexture()
{
    auto earth_texture = Engine::getInstance()->getTexture("searth");
    if (earth_texture == nullptr)
    {
        return;
    }
    Engine::getInstance()->setRenderTarget(earth_texture);
    Engine::getInstance()->fillColor({ 0, 0, 0, 255 }, 0, 0, COORD_COUNT * TILE_W * 2, COORD_COUNT * TILE_H * 2);

    if (TextureManager::getInstance()->getTextureGroup("smap-earth")->getTextureCount() > 0)
    {
        TextureManager::getInstance()->renderTexture("smap-earth", submap_info_->ID, 0, 0);
    }
    else
    {
        //二者之差是屏幕中心与大纹理的中心的距离
        for (int i1 = 0; i1 < COORD_COUNT; i1++)
        {
            for (int i2 = 0; i2 < COORD_COUNT; i2++)
            {
                auto p = getPositionOnWholeEarth(i1, i2);
                int h = submap_info_->BuildingHeight(i1, i2);
                int num = submap_info_->Earth(i1, i2) / 2;
                //无高度地面
                if (num > 0 && h <= 2)
                {
                    TextureManager::getInstance()->renderTexture("smap", num, p.x, p.y);
                }
            }
        }
    }
    Engine::getInstance()->resetRenderTarget();
}

void SubScene::stopWalking()
{
    cancelWalking();
    way_que_.clear();
    setMouseEventPoint(-1, -1);
    total_step_ = 0;
}

bool SubScene::checkArrival()
{
    bool event = checkEvent3(man_x_, man_y_);
    if (isExit(man_x_, man_y_) || isJumpSubScene(man_x_, man_y_))
    {
        stopWalking();
        return true;
    }
    return event;
}

void SubScene::walkScriptStep(int x, int y)
{
    tryWalk(x, y);
    do
    {
        drawAndPresent();
        updateWalking();
    } while (walking_);
    walk_next_started_ = -1;
}
