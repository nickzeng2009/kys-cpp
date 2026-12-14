#include "MainScene.h"
#include "Console.h"
#include "DayNightSystem.h"
#include "Event.h"
#include "Fade.h"
#include "Font.h"
#include "GameUtil.h"
#include "GrpIdxFile.h"
#include "MainScenePaper.h"
#include "Random.h"
#include "Save.h"
#include "SubScene.h"
#include "TextureManager.h"
#include "UI.h"
#include "UISave.h"
#include "Weather.h"
#include "filefunc.h"
#include "strfunc.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <utility>

namespace
{
    //大地图四邻：left=x-1 right=x+1 up=y-1 down=y+1（同 Scene::getTowardsPosition）
    constexpr int DIRS[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };

    //大地图投放条目的出现条件：role 0「无用」位图的某一位（等价脚本的 fmod(floor(无用/位),2)==值），cond_bit<0 = 恒满足
    bool npcConditionMet(const MainScene::MainMapNpc& npc)
    {
        return npc.cond_bit < 0 || Save::getInstance()->getRole(0)->UnUse / npc.cond_bit % 2 == npc.cond_value;
    }
}

MainScene::MainScene()
{
    full_window_ = 1;
    COORD_COUNT = MAINMAP_COORD_COUNT;

    if (!data_readed_)
    {
        MapSquareInt earth_layer1(COORD_COUNT), surface_layer1(COORD_COUNT), building_layer1(COORD_COUNT);

        earth_layer_.resize(COORD_COUNT);
        surface_layer_.resize(COORD_COUNT);
        building_layer_.resize(COORD_COUNT);
        build_x_layer_.resize(COORD_COUNT);
        build_y_layer_.resize(COORD_COUNT);

        int length = COORD_COUNT * COORD_COUNT * sizeof(MAP_INT);

        GrpIdxFile::readFile(GameUtil::PATH() + "resource/earth.002", &earth_layer1.data(0), length);
        GrpIdxFile::readFile(GameUtil::PATH() + "resource/surface.002", &surface_layer1.data(0), length);
        GrpIdxFile::readFile(GameUtil::PATH() + "resource/building.002", &building_layer1.data(0), length);
        GrpIdxFile::readFile(GameUtil::PATH() + "resource/buildx.002", &build_x_layer_.data(0), length);
        GrpIdxFile::readFile(GameUtil::PATH() + "resource/buildy.002", &build_y_layer_.data(0), length);

        divide2(earth_layer1, earth_layer_);
        divide2(surface_layer1, surface_layer_);
        divide2(building_layer1, building_layer_);
    }
    data_readed_ = true;

    cloud_group_ = std::make_shared<CloudGroup>();
    cloud_group_->init(100, COORD_COUNT * TILE_W * 2, COORD_COUNT * TILE_H * 2);
    addChild(cloud_group_);
    //getEntrance();
    addChild(Weather::getInstance());
}

MainScene::~MainScene()
{
}

std::shared_ptr<MainScene> MainScene::getInstance()
{
    static std::shared_ptr<MainScene> ms = []() -> std::shared_ptr<MainScene>
    {
        //{
        //    LOG("Main scene mode: Paper\n");
        //    return std::make_shared<MainScenePaper>();
        //}
        //LOG("Main scene mode: Normal\n");
        return std::make_shared<MainScene>();
    }();
    return ms;
}

void MainScene::divide2(MapSquareInt& m1, MapSquare<Object>& m)
{
    for (int i = 0; i < m1.squareSize(); i++)
    {
        m1.data(i) /= 2;
        if (m1.data(i) > 0)
        {
            m.data(i).tex_ = TextureManager::getInstance()->getTexture("mmap", m1.data(i));
            auto pic = m1.data(i);
            auto& a = m.data(i);
            if (pic == 419 || pic >= 306 && pic <= 335)
            {
                a.material_ = ObjectMaterial::Water;
                a.can_walk_ = 0;
            }
            else if (pic >= 179 && pic <= 181 || pic >= 253 && pic <= 335 || pic >= 508 && pic <= 511)
            {
                a.material_ = ObjectMaterial::Water;
                a.can_walk_ = 1;
            }
            else if (pic >= 1008 && pic <= 1164 || pic >= 1214 && pic <= 1238)
            {
                a.material_ = ObjectMaterial::Wood;
            }
        }
        else
        {
            m.data(i).tex_ = nullptr;
        }
    }
}

void MainScene::draw()
{
    Color ambient_color{ 255, 255, 255, 255 };
    Engine::getInstance()->setRenderTarget("scene");

    struct DrawInfo
    {
        int index;
        TextureWarpper* tex;
        Point p;
        double zoom = 1;
    };

    //Timer t1;
    //std::map<int, DrawInfo> map;
    static std::vector<DrawInfo> building_vec(10000);
    int building_count = 0;
    //TextureManager::getInstance()->renderTexture("mmap", 0, 0, 0);
    Engine::getInstance()->fillColor({ 0, 0, 0, 255 }, 0, 0, -1, -1);

    //新的画地面方法
    if (TextureManager::getInstance()->getTextureGroup("mmap-earth")->getTextureCount() > 0)
    {
        const int earth_size = TILE_W * 480 * 2;
        auto pe = getWalkingPositionOnRender(0, 0);
        int earth_x = pe.x - earth_size / 2;
        int earth_y = pe.y - TILE_H * 2 + 1;
        int view_w, view_h;
        Engine::getInstance()->getAssistTextureSize("scene", view_w, view_h);
        Engine::getInstance()->createAssistTexture("temp", view_w, view_h);
        Engine::getInstance()->setRenderTarget("temp");
        for (int i = 0; i < 8; i++)
        {
            for (int j = 0; j < 8; j++)
            {
                int x = i * earth_size / 8 + earth_x;
                int y = j * earth_size / 8 / 2 + earth_y;
                int w = earth_size / 8;
                int h = earth_size / 8 / 2;
                if (x > view_w || y > view_h || x + w < 0 || y + h < 0)
                {
                    continue;
                }
                TextureManager::getInstance()->renderTexture("mmap-earth", i + j * 8, i * earth_size / 8 + earth_x, j * earth_size / 8 / 2 + earth_y);
            }
        }
        Engine::getInstance()->setRenderTarget("scene");
        std::vector<float> brightness_v(4, 0);
        brightness_v[0] = 0.5f;
        brightness_v[2] = 0;
        std::vector<Color> color_v(4, ambient_color);
        auto temp_texture = Engine::getInstance()->getTexture("temp");
        Rect r = { 0, 0, view_w, view_h };
        Engine::getInstance()->renderTextureLight(temp_texture, nullptr, &r, color_v, brightness_v);
    }

    //下面的15是下方较高贴图的余量，其余场景同
    for (int sum = -view_sum_region_; sum <= view_sum_region_ + 15; sum++)
    {
        for (int i = -view_width_region_; i <= view_width_region_; i++)
        {
            int ix = man_x_ + i + (sum / 2);
            int iy = man_y_ - i + (sum - sum / 2);
            auto p = getWalkingPositionOnRender(ix, iy);
            p.x += x_;
            p.y += y_;
            //auto p = getMapPoint(ix, iy, *_Mx, *_My);
            if (!isOutLine(ix, iy))
            {
                //共分3层，地面，表面，建筑，主角包括在建筑中
                if (TextureManager::getInstance()->getTextureGroup("mmap-earth")->getTextureCount() == 0)
                {
                    //调试模式下不画出地面，图的数量太多占用CPU很大--取消
                    if (earth_layer_.data(ix, iy).getTexture())
                    {
                        TextureManager::getInstance()->renderTexture(earth_layer_.data(ix, iy).getTexture(), p.x, p.y, { ambient_color });
                    }
                    if (surface_layer_.data(ix, iy).getTexture())
                    {
                        TextureManager::getInstance()->renderTexture(surface_layer_.data(ix, iy).getTexture(), p.x, p.y, { ambient_color });
                    }
                }
                if (building_layer_.data(ix, iy).getTexture())
                {
                    //根据图片的宽度计算图的中点, 为避免出现小数, 实际是中点坐标的2倍
                    //次要排序依据是y坐标
                    //直接设置z轴
                    auto tex = building_layer_.data(ix, iy).getTexture();
                    auto w = tex->w;
                    auto h = tex->h;
                    auto dy = tex->dy;
                    int c = ((ix + iy) - (w + TILE_W * 2 - 1) / (TILE_W * 2) - (dy - h + 1) / (TILE_H / 2)) * 1024 + ix;
                    //map[2 * c + 1] = { 2*c+1, t, p };
                    building_vec[building_count++] = { 2 * c + 1, tex, p };
                }
                if (ix == man_x_ && iy == man_y_)
                {
                    if (isWater(man_x_, man_y_))
                    {
                        man_pic_ = SHIP_PIC_0 + Scene::towards_ * SHIP_PIC_COUNT + step_;
                    }
                    else
                    {
                        man_pic_ = playerWalkPic0() + Scene::towards_ * MAN_PIC_COUNT + step_;    //每个方向的第一张是静止图
                        if (rest_time_ >= BEGIN_REST_TIME)
                        {
                            man_pic_ = playerRestPic0() + Scene::towards_ * REST_PIC_COUNT + (rest_time_ - BEGIN_REST_TIME) / REST_INTERVAL % REST_PIC_COUNT;
                        }
                    }
                    double visual_x = ix + (walking_ ? (walk_to_.x - ix) * walk_progress_ : 0);
                    double visual_y = iy + (walking_ ? (walk_to_.y - iy) * walk_progress_ : 0);
                    int c = int(std::lround(2 * (1024 * (visual_x + visual_y) + visual_x)));
                    auto man_p = getPositionOnRender(ix, iy, man_x_, man_y_);
                    man_p.x += x_;
                    man_p.y += y_;
                    building_vec[building_count++] = { c, TextureManager::getInstance()->getTexture("mmap", man_pic_), man_p };
                }
            }
        }
    }
    //投放的人物与明雷：与静止的主角同一排序键，随建筑一起排序绘制（自动获得遮挡与昼夜光照）
    for (auto& npc : npcs_)
    {
        if (building_count >= int(building_vec.size())) { break; }
        auto p = getWalkingPositionOnRender(npc.x, npc.y, man_x_, man_y_);
        p.x += x_;
        p.y += y_;
        if (npc.zoom != 1)
        {
            //缩放后锚点偏移仍按原图尺寸算（TextureManager::renderTexture），补差值让脚底仍落在格点
            p.x += int(npc.tex->dx * (1 - npc.zoom));
            p.y += int(npc.tex->dy * (1 - npc.zoom));
        }
        building_vec[building_count++] = { 2 * (1024 * (npc.x + npc.y) + npc.x), npc.tex, p, npc.zoom };
    }

    auto sort_building = [](DrawInfo& d1, DrawInfo& d2)
    {
        return d1.index < d2.index;
    };
    std::sort(building_vec.begin(), building_vec.begin() + building_count, sort_building);
    for (int i = 0; i < building_count; i++)
    {
        auto& d = building_vec[i];
        std::vector<float> brightness_v(4, 0);
        brightness_v[0] = 1.0f;
        brightness_v[2] = 0;
        TextureManager::getInstance()->renderTexture(d.tex, d.p.x, d.p.y,
            { ambient_color, 255, d.zoom, d.zoom, 0, 0, std::vector<Color>(4, ambient_color), brightness_v });
    }
    auto p = getWalkingPositionOnRender(cursor_x_, cursor_y_);
    TextureManager::getInstance()->renderTexture("mmap", 1, p.x, p.y, { { 255, 255, 255, 255 }, 128 });

    //LOG("%d buildings in %g s.\n", building_count, t1.getElapsedTime());
    //Engine::getInstance()->setColor(Engine::getInstance()->getTexture(), { 227, 207, 87, 255 });
    renderLanternScene({ render_center_x_ + x_, render_center_y_ + y_ - TILE_H * 3 });
}

void MainScene::backRun()
{
    rest_time_++;    //只要出现走动，rest_time就会清零
    //云的贴图
    auto offset = walking_ ? getWalkOffset() : Point{ 0, 0 };
    view_cloud_ = cloud_group_->setPositionOnScreen(man_x_, man_y_, render_center_x_ + offset.x, render_center_y_ + offset.y);

    Weather::getInstance()->setWeather(inNorth(), view_cloud_);
}

void MainScene::dealEvent(EngineEvent& e)
{
    auto engine = Engine::getInstance();
    //待触发的交互：撞上 / 走近时方向键往往还按着，而随后的菜单每帧轮询方向，会把确认框的默认焦点从「確認」挪到「取消」
    //（按住方向撞明雷 → 确认框一弹出焦点就在"取消"上）。等方向键都松开了才触发，期间不处理别的输入
    if (pending_interact_.x >= 0)
    {
        cancelWalking();
        way_que_.clear();
        if (!directionHeld())
        {
            Point p = pending_interact_;
            pending_interact_ = { -1, -1 };
            interactNpc(npcAt(p.x, p.y));
        }
        return;
    }
    bool arrived = updateWalking();
    checkAutoNpcs();
    if (arrived
        && checkEntrance(man_x_, man_y_))
    {
        way_que_.clear();
        setMouseEventPoint(-1, -1);
        total_step_ = 0;
    }
    if (!walking_ && way_que_.empty() && mouse_event_x_ >= 0 && mouse_event_y_ >= 0)
    {
        auto target = Point{ mouse_event_x_, mouse_event_y_ };
        setMouseEventPoint(-1, -1);
        if (calDistance(man_x_, man_y_, target.x, target.y) == 1)
        {
            towards_ = calTowards(man_x_, man_y_, target.x, target.y);
            checkEntrance(target.x, target.y);
            requestInteract(npcAt(target.x, target.y));    //鼠标点到的人物 / 明雷：走到相邻后面向交互
        }
        walk_next_started_ = -1;
    }
    //强制进入，通常用于开始
    if (force_submap_ >= 0)
    {
        cancelWalking();
        way_que_.clear();
        setMouseEventPoint(-1, -1);
        setVisible(true);
        const int finished = force_submap_;    // 本轮要进的图；run() 期间脚本可能登记下一站（接引使带路 gosubmap）
        auto sub_map = std::make_shared<SubScene>(force_submap_);
        sub_map->setManViewPosition(force_submap_x_, force_submap_y_);
        sub_map->setTowards(towards_);
        sub_map->setForceBeginEvent(force_event_);
        sub_map->run();
        towards_ = sub_map->towards_;
        reloadMainMapNpcs();    //回大地图：重建投放（明雷重生、剧情已办完的不再出现）
        //Fade::fadeIn(8);
        if (force_submap_ == finished)    // 期间没登记新的强制进图才清。读档进图也走这条路：在客栈里存档、读档后找接引使带路，下一站不能被这里抹掉（2026-12-13）
        {
            force_submap_ = -1;
            force_event_ = -1;
        }
    }

    // Tab激活控制台
    if (e.type == EVENT_KEY_UP && e.key.key == K_TAB
        || (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_BACK))
    {
        cancelWalking();
        way_que_.clear();
        setMouseEventPoint(-1, -1);
        Console c;
    }
    if ((e.type == EVENT_KEY_UP && e.key.key == K_ESCAPE)
        || (e.type == EVENT_MOUSE_BUTTON_UP && e.button.button == BUTTON_RIGHT)
        //|| (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_START)
        || engine->gameControllerGetButton(GAMEPAD_BUTTON_START))
    {
        cancelWalking();
        way_que_.clear();
        setMouseEventPoint(-1, -1);
        UI::getInstance()->run();
    }
    //面向投放的人物 / 明雷按确认（判定同 SubScene::dealEvent）
    if ((e.type == EVENT_KEY_UP && (e.key.key == K_RETURN || e.key.key == K_SPACE))
        || (e.type == EVENT_GAMEPAD_BUTTON_UP && e.gbutton.button == GAMEPAD_BUTTON_SOUTH))
    {
        cancelWalking();
        int fx = man_x_, fy = man_y_;
        getTowardsPosition(man_x_, man_y_, towards_, &fx, &fy);
        requestInteract(npcAt(fx, fy));
    }
    //LOG("{} {} {}\n",current_frame_, Engine::getTicks(), Timer::getNowAsString());
    int x = man_x_, y = man_y_;
    if (!walking_ && (walkingDuration() || engine->getTicks() - pre_pressed_ticks_ > key_walk_delay_))
    {
        //键盘走路部分，检测4个方向键
        int pressed = 0;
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
            if (i != pre_pressed_ && engine->checkKeyPress(i))
            {
                pressed = i;
            }
        }
        if (pressed == 0 && engine->checkKeyPress(pre_pressed_))
        {
            pressed = pre_pressed_;
        }
        pre_pressed_ = pressed;

        if (pressed)
        {
            way_que_.clear();
            setMouseEventPoint(-1, -1);
            //注意，中间空出几个步数是为了可以单步行动，子场景同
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
            if (rest_time_ > 2) { total_step_ = 0; }    //虚拟按键中间可能出现空白帧，此处减少清空的情况，为了第一步可以不连续
        }

        if (pressed && !walking_ && checkEntrance(x, y))
        {
            way_que_.clear();
            total_step_ = 0;
        }

        if (!way_que_.empty())
        {
            Point p = way_que_.back();
            x = p.x;
            y = p.y;
            auto tw = calTowards(man_x_, man_y_, x, y);
            if (tw != Towards_None)
            {
                towards_ = tw;
            }
            tryWalk(x, y);
            way_que_.pop_back();
            if (!walking_ && way_que_.empty() && mouse_event_x_ >= 0 && mouse_event_y_ >= 0)
            {
                towards_ = calTowards(man_x_, man_y_, mouse_event_x_, mouse_event_y_);
                if (checkEntrance(mouse_event_x_, mouse_event_y_))
                {
                    way_que_.clear();
                    setMouseEventPoint(-1, -1);
                }
            }
        }
    }
    int cursor_mx, cursor_my;
    engine->getMouseStateInStartWindow(cursor_mx, cursor_my);
    auto cursor = getWalkingMousePosition(cursor_mx, cursor_my);
    cursor_x_ = cursor.x;
    cursor_y_ = cursor.y;

    //鼠标寻路
    if (e.type == EVENT_MOUSE_BUTTON_UP && e.button.button == BUTTON_LEFT)
    {
        setMouseEventPoint(-1, -1);
        int mx, my;
        Engine::getInstance()->getMouseStateInStartWindow(mx, my);
        Point p = getWalkingMousePosition(mx, my);
        x = walking_ ? walk_to_.x : man_x_;
        y = walking_ ? walk_to_.y : man_y_;
        way_que_.clear();
        if (canWalk(p.x, p.y) /* && !isOutScreen(p.x, p.y)*/)
        {
            FindWay(x, y, p.x, p.y);
        }
        else if (auto npc = npcAt(p.x, p.y); npc && npc->kind != MainMapNpc::Stand)
        {
            //同"点建筑找入口"：寻路到其四邻的可走格，走到后的交互见上方 mouse_event 到达逻辑
            std::vector<Point> ps;
            for (auto& d : DIRS)
            {
                if (canWalk(p.x + d[0], p.y + d[1])) { ps.push_back({ p.x + d[0], p.y + d[1] }); }
            }
            if (!ps.empty())
            {
                RandomDouble r;
                Point q = ps[r.rand_int(ps.size())];
                FindWay(x, y, q.x, q.y);
                setMouseEventPoint(p.x, p.y);
            }
        }
        //如果是建筑，在此建筑的附近试图查找入口
        if (isBuilding(p.x, p.y))
        {
            int buiding_x = build_x_layer_.data(p.x, p.y);
            int buiding_y = build_y_layer_.data(p.x, p.y);
            bool found_entrance = false;
            for (int ix = buiding_x + 1; ix > buiding_x - 9; ix--)
            {
                for (int iy = buiding_y + 1; iy > buiding_y - 9; iy--)
                {
                    if (build_x_layer_.data(ix, iy) == buiding_x && build_y_layer_.data(ix, iy) == buiding_y && checkEntrance(ix, iy, true))
                    {
                        p.x = ix;
                        p.y = iy;    //p的值变化了
                        found_entrance = true;
                        break;
                    }
                }
                if (found_entrance)
                {
                    break;
                }
            }
            if (found_entrance)
            {
                //在入口四周查找一个可以走到的地方
                std::vector<Point> ps;
                if (canWalk(p.x - 1, p.y))
                {
                    ps.push_back({ p.x - 1, p.y });
                }
                if (canWalk(p.x + 1, p.y))
                {
                    ps.push_back({ p.x + 1, p.y });
                }
                if (canWalk(p.x, p.y - 1))
                {
                    ps.push_back({ p.x, p.y - 1 });
                }
                if (canWalk(p.x, p.y + 1))
                {
                    ps.push_back({ p.x, p.y + 1 });
                }
                if (!ps.empty())
                {
                    RandomDouble r;
                    int i = r.rand_int(ps.size());
                    FindWay(x, y, ps[i].x, ps[i].y);
                    setMouseEventPoint(p.x, p.y);
                }
            }
        }
    }
    if (!walking_) { walk_next_started_ = -1; }
}

void MainScene::onEntrance()
{
    calViewRegion();
    reloadMainMapNpcs();
    //if (force_submap_ >= 0)
    //{
    //    forceEnterSubScene(force_submap_, force_submap_x_, force_submap_y_);
    //}
    //一大块地面的纹理
    //earth_texture = Engine::getInstance()->createRenderedTexture(COORD_COUNT * TILE_W * 2, COORD_COUNT * TILE_H * 2);
}

void MainScene::onExit()
{
}

void MainScene::onPressedCancel()
{
}

void MainScene::tryWalk(int x, int y)
{
    if (walking_) { return; }
    if (canWalk(x, y))
    {
        if (!beginWalking(x, y, man_x_, man_y_))
        {
            setManPosition(x, y);
        }
    }
    else if (auto npc = npcAt(x, y); npc && npc->kind == MainMapNpc::Monster)
    {
        requestInteract(npc);    //撞上明雷即开战（等方向键松开后的那一帧触发）
        return;
    }
    step_++;
    if (isWater(man_x_, man_y_))
    {
        step_ = step_ % SHIP_PIC_COUNT;
    }
    else
    {
        if (step_ >= MAN_PIC_COUNT)
        {
            step_ = 1;
        }
    }
    rest_time_ = 0;
}

void MainScene::setEntrance()
{
}

bool MainScene::isBuilding(int x, int y)
{
    if (isOutLine(x, y))
    {
        return false;
    }
    return (building_layer_.data(build_x_layer_.data(x, y), build_y_layer_.data(x, y)).getTexture() != nullptr);
}

int MainScene::isWater(int x, int y)
{
    return earth_layer_.data(x, y).material_ == ObjectMaterial::Water;
}

bool MainScene::isOutScreen(int x, int y)
{
    return (abs(man_x_ - x) >= 2 * view_width_region_ || abs(man_y_ - y) >= view_sum_region_);
}

bool MainScene::canWalk(int x, int y)
{
    //这里不需要加，实际上入口都是无法走到的
    if (isOutLine(x, y) || isBuilding(x, y))    // || isWater(x, y))
    {
        return false;
    }
    return npcAt(x, y) == nullptr;    //投放的人物与明雷一律挡路
}

bool MainScene::checkEntrance(int x, int y, bool only_check /*= false*/)
{
    for (int i = 0; i < Save::getInstance()->getSubMapInfos().size(); i++)
    {
        auto s = Save::getInstance()->getSubMapInfo(i);
        if (x == s->MainEntranceX1 && y == s->MainEntranceY1 || x == s->MainEntranceX2 && y == s->MainEntranceY2)
        {
            bool can_enter = false;
            if (s->EntranceCondition == 0)
            {
                can_enter = true;
            }
            else if (s->EntranceCondition == 2)
            {
                //注意进入条件2的设定
                for (auto r : Save::getInstance()->Team)
                {
                    if (Save::getInstance()->getRole(r)->Speed >= 70)
                    {
                        can_enter = true;
                        break;
                    }
                }
            }
            if (only_check)
            {
                return true;
            }
            if (can_enter)
            {
                cancelWalking();
                way_que_.clear();
                setMouseEventPoint(-1, -1);
                UISave::autoSave();
                //这里看起来要主动多画一帧，待修
                drawAndPresent();
                auto sub_map = std::make_shared<SubScene>(i);
                sub_map->setManViewPosition(s->EntranceX, s->EntranceY);
                sub_map->run();
                towards_ = sub_map->towards_;
                reloadMainMapNpcs();    //回大地图：重建投放
                //Fade::fadeIn(8);
                return true;
            }
        }
    }
    return false;
}

void MainScene::forceEnterSubScene(int submap_id, int x, int y, int event)
{
    force_submap_ = submap_id;
    if (x >= 0)
    {
        force_submap_x_ = x;
    }
    if (y >= 0)
    {
        force_submap_y_ = y;
    }
    force_event_ = event;
    setVisible(false);
}

void MainScene::reloadMainMapNpcs()
{
    npcs_.clear();
    last_x_ = man_x_;
    last_y_ = man_y_;    //刚进大地图不触发 auto 型：走到相邻格才算
    std::string path = GameUtil::PATH() + "script/mainmap-npc.txt";
    if (const char* override_path = std::getenv("KYS_AUTOTEST_MAINNPC")) { path = override_path; }    //回归用：清单指到临时文件，不碰游戏目录
    if (!filefunc::fileExist(path))
    {
        LOG("[mainmap] list file not found, feature off\n");
        return;
    }
    auto is_int = [](const std::string& s) { return !s.empty() && s.find_first_not_of("-0123456789") == std::string::npos; };
    static const std::pair<const char*, MainMapNpc::Kind> KINDS[] = {
        { "monster", MainMapNpc::Monster }, { "auto", MainMapNpc::Auto }, { "talk", MainMapNpc::Talk }, { "stand", MainMapNpc::Stand } };
    int line_no = 0;
    for (auto& line : strfunc::splitString(filefunc::readFileToString(path), "\n"))
    {
        line_no++;
        if (!line.empty() && line.back() == '\r') { line.pop_back(); }    //Windows 编辑器存出的 CRLF
        auto f = strfunc::splitString(line, ",");
        if (f.empty() || f[0].empty() || f[0][0] == '#') { continue; }
        auto skip = [&](const char* why) { LOG("[mainmap] skip line {}: {} ({})\n", line_no, line, why); };
        auto drop = [&](const char* kind, int x, int y, const char* why) { LOG("[mainmap] drop {} at ({},{}): {}\n", kind, x, y, why); };
        MainMapNpc npc;
        const char* kind_name = nullptr;
        for (auto& [name, kind] : KINDS)
        {
            if (f[0] == name) { kind_name = name; npc.kind = kind; break; }
        }
        if (!kind_name) { skip("kind"); continue; }
        if (f.size() < 4 || !is_int(f[1]) || !is_int(f[2])) { skip("x, y"); continue; }
        npc.x = atoi(f[1].c_str());
        npc.y = atoi(f[2].c_str());
        //贴图：fightNNN = 战斗站立帧（帧号 = fightframe.txt 首个可用 style 的每向帧数，规则同 SubScene::placeTeammatesAtHome）；smap:N = 小地图站桩
        const auto& pic = f[3];
        if (pic.rfind("fight", 0) == 0 && is_int(pic.substr(5)))
        {
            auto group_name = std::format("fight/fight{:03}", atoi(pic.c_str() + 5));
            std::vector<int> frames;
            strfunc::findNumbers(TextureManager::getInstance()->getTextureGroup(group_name)->getFileContent("fightframe.txt"), &frames);
            for (int k = 0; k + 1 < frames.size(); k += 2)
            {
                if (frames[k + 1] > 0)
                {
                    npc.tex = TextureManager::getInstance()->getTexture(group_name, frames[k + 1]);
                    break;
                }
            }
        }
        else if (pic.rfind("smap:", 0) == 0 && is_int(pic.substr(5)))
        {
            npc.zoom = 0.72;    //小地图人物帧比大地图主角高三到五成
            npc.tex = TextureManager::getInstance()->getTexture("smap", atoi(pic.c_str() + 5));
        }
        if (npc.tex) { npc.tex->load(); }
        if (!npc.tex || !npc.tex->tex[0]) { skip("pic"); continue; }
        //贴图之后：剩 0 个 = 仅 stand；剩 1 个 = 事件号或阵号（正整数）；剩 2 个 = 仅 stand 的条件；剩 3 个 = 事件号 + 条件
        size_t rest = f.size() - 4;
        bool has_event = (rest == 1 || rest == 3), has_cond = (rest == 2 || rest == 3);
        bool ok = (rest == 0 && npc.kind == MainMapNpc::Stand) || (has_event && npc.kind != MainMapNpc::Stand)
            || (rest == 2 && npc.kind == MainMapNpc::Stand);
        ok = ok && (!has_event || (is_int(f[4]) && atoi(f[4].c_str()) > 0));
        if (has_cond)
        {
            size_t c = has_event ? 5 : 4;    //条件位、条件值的位置
            int bit = atoi(f[c].c_str()), value = atoi(f[c + 1].c_str());
            ok = ok && is_int(f[c]) && is_int(f[c + 1]) && bit > 0 && (value == 0 || value == 1);
            npc.cond_bit = bit;
            npc.cond_value = value;
        }
        if (!ok) { skip("event or condition"); continue; }
        if (has_event) { npc.battle_or_event = atoi(f[4].c_str()); }
        if (!npcConditionMet(npc))
        {
            LOG("[mainmap] npc at ({},{}) hidden (condition)\n", npc.x, npc.y);
            continue;
        }
        if (isOutLine(npc.x, npc.y)) { drop(kind_name, npc.x, npc.y, "out of map"); continue; }
        if (isBuilding(npc.x, npc.y)) { drop(kind_name, npc.x, npc.y, "on building"); continue; }
        if (npc.x == man_x_ && npc.y == man_y_) { drop(kind_name, npc.x, npc.y, "player here"); continue; }
        if (npcAt(npc.x, npc.y)) { drop(kind_name, npc.x, npc.y, "duplicate cell"); continue; }
        npcs_.push_back(npc);
    }
    LOG("[mainmap] loaded {} npcs from {}\n", npcs_.size(), path);
}

void MainScene::refreshNpcConditions()
{
    for (auto it = npcs_.begin(); it != npcs_.end();)
    {
        if (npcConditionMet(*it)) { ++it; }
        else
        {
            LOG("[mainmap] npc at ({},{}) gone (condition)\n", it->x, it->y);
            it = npcs_.erase(it);
        }
    }
}

void MainScene::checkAutoNpcs()
{
    if (man_x_ == last_x_ && man_y_ == last_y_) { return; }
    last_x_ = man_x_;
    last_y_ = man_y_;
    for (auto& d : DIRS)
    {
        auto npc = npcAt(man_x_ + d[0], man_y_ + d[1]);
        if (npc && npc->kind == MainMapNpc::Auto && !npc->triggered) { requestInteract(npc); return; }
    }
}

void MainScene::requestInteract(MainMapNpc* npc)
{
    if (!npc) { return; }
    cancelWalking();
    way_que_.clear();
    setMouseEventPoint(-1, -1);
    total_step_ = 0;
    pending_interact_ = { npc->x, npc->y };
}

bool MainScene::directionHeld()
{
    auto engine = Engine::getInstance();
    for (auto k : { K_LEFT, K_RIGHT, K_UP, K_DOWN, K_A, K_D, K_W, K_S })
    {
        if (engine->checkKeyPress(k)) { return true; }
    }
    for (auto b : { GAMEPAD_BUTTON_DPAD_LEFT, GAMEPAD_BUTTON_DPAD_RIGHT, GAMEPAD_BUTTON_DPAD_UP, GAMEPAD_BUTTON_DPAD_DOWN })
    {
        if (engine->gameControllerGetButton(b)) { return true; }
    }
    return false;
}

void MainScene::interactNpc(MainMapNpc* npc)
{
    if (!npc) { return; }
    cancelWalking();
    way_que_.clear();
    setMouseEventPoint(-1, -1);
    total_step_ = 0;
    int x = npc->x, y = npc->y, id = npc->battle_or_event;
    if (npc->kind == MainMapNpc::Monster)
    {
        //先移除再开战：战毕即消失，按住方向键不会原地反复触发
        npcs_.erase(npcs_.begin() + (npc - npcs_.data()));
        bool win = Event::getInstance()->tryBattle(id, 0);    //第二参 0 = 战败不给经验
        LOG("[mainmap] monster at ({},{}) battle #{} {}, removed\n", x, y, id, win ? "win" : "lose");
        if (win) { Event::getInstance()->tryRecruitPet(id); }    //打赢后判定收服野怪（不满足条件时静默）
    }
    else if (npc->kind != MainMapNpc::Stand)
    {
        LOG("[mainmap] {} npc at ({},{}) event {}\n", npc->kind == MainMapNpc::Auto ? "auto" : "talk", x, y, id);
        npc->triggered = true;
        Event::getInstance()->callEvent(id);    //无小地图上下文：脚本只能用对话 / 战斗 / 物品 / 标记位类指令（依赖小地图的见 Event.cpp 判空）
        refreshNpcConditions();                 //剧情置位后当场消失；此后 npc 可能已失效，不要再碰
    }
}
