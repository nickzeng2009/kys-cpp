#include "Menu.h"
#include "Button.h"

Menu::Menu()
{
    active_child_ = 0;
}

Menu::~Menu()
{
}

void Menu::dealEvent(EngineEvent& e)
{
    if (deal_event_ == 0) { return; }
    Direct direct = DIrectNone;
    if (ud_style_ == 0)
    {
        //此处处理键盘响应
        if (e.type == EVENT_KEY_DOWN)
        {
            switch (e.key.key)
            {
            case K_LEFT:
                direct = DirectLeft;
                break;
            case K_UP:
                direct = DirectUp;
                break;
            case K_RIGHT:
                direct = DirectRight;
                break;
            case K_DOWN:
                direct = DirectDown;
                break;
            default:
                break;
            }
        }
    }
    else if (ud_style_ == 1)
    {
        if (e.type == EVENT_KEY_DOWN)
        {
            switch (e.key.key)
            {
            case K_PAGEUP:
                direct = DirectUp;
                break;
            case K_PAGEDOWN:
                direct = DirectDown;
                break;
            default:
                break;
            }
        }
    }
    //if (ud_style_ == 0)    //检查这个事件的反应比较慢
    //{
    //    if (e.type == EVENT_GAMEPAD_BUTTON_UP)
    //    {
    //        auto engine = Engine::getInstance();
    //        if (lr_style_ == 0)
    //        {
    //            if (e.gbutton.button == GAMEPAD_BUTTON_DPAD_UP)
    //            {
    //                direct = DirectUp;
    //            }
    //            if (e.gbutton.button == GAMEPAD_BUTTON_DPAD_DOWN)
    //            {
    //                direct = DirectDown;
    //            }
    //            if (e.gbutton.button == GAMEPAD_BUTTON_DPAD_LEFT)
    //            {
    //                direct = DirectLeft;
    //            }
    //            if (e.gbutton.button == GAMEPAD_BUTTON_DPAD_RIGHT)
    //            {
    //                direct = DirectRight;
    //            }
    //        }
    //        if (lr_style_ == 1)
    //        {
    //            if (e.gbutton.button == GAMEPAD_BUTTON_RIGHT_SHOULDER)
    //            {
    //                direct = DirectRight;
    //            }
    //            if (e.gbutton.button == GAMEPAD_BUTTON_LEFT_SHOULDER)
    //            {
    //                direct = DirectLeft;
    //            }
    //        }
    //    }
    //}
    if (ud_style_ == 0)
    {
        //if (e.type == EVENT_GAMEPAD_BUTTON_DOWN)
        {
            auto engine = Engine::getInstance();
            if (lr_style_ == 0)
            {
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_UP))
                {
                    direct = DirectUp;
                    engine->setInterValControllerPress(200);
                }
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_DOWN))
                {
                    direct = DirectDown;
                    engine->setInterValControllerPress(200);
                }
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_LEFT))
                {
                    direct = DirectLeft;
                    engine->setInterValControllerPress(200);
                }
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_DPAD_RIGHT))
                {
                    direct = DirectRight;
                    engine->setInterValControllerPress(200);
                }
            }
            if (lr_style_ == 1)
            {
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_RIGHT_SHOULDER))
                {
                    direct = DirectRight;
                    engine->setInterValControllerPress(200);
                }
                if (engine->gameControllerGetButton(GAMEPAD_BUTTON_LEFT_SHOULDER))
                {
                    direct = DirectLeft;
                    engine->setInterValControllerPress(200);
                }
            }
        }
    }
    if (direct != DIrectNone)
    {
        //如果全都没被选中，一般是鼠标漂到外边，则先选中上次的
        bool all_normal = checkAllNormal();
        setAllChildState(NodeNormal);
        if (all_normal)
        {
            //当前的如果不显示，则找第一个
            if (active_child_ < childs_.size() && !childs_[active_child_]->getVisible())
            {
                active_child_ = findFristVisibleChild();
            }
        }
        else
        {
            active_child_ = findNextVisibleChild(active_child_, direct);
        }
        forceActiveChild();
    }
    if (e.type == EVENT_MOUSE_MOTION
        || ((e.type == EVENT_MOUSE_BUTTON_DOWN || e.type == EVENT_MOUSE_BUTTON_UP) && e.button.button == BUTTON_LEFT))
    {
        size_t active_child = active_child_;
        if (active_child_ >= 0 && active_child < childs_.size() && childs_[active_child]->getState() != NodeNormal)
        {
            for (size_t i = 0; i < childs_.size(); i++)
            {
                if (i != active_child && childs_[i]->getState() != NodeNormal)
                {
                    childs_[i]->setState(NodeNormal);
                }
            }
        }
    }
}

void Menu::arrange(int x, int y, int inc_x, int inc_y)
{
    for (auto c : childs_)
    {
        if (c->getVisible())
        {
            c->setPosition(x_ + x, y_ + y);
            x += inc_x;
            y += inc_y;
        }
    }
}

void Menu::onPressedOK()
{
    if (checkAllNormal())
    {
        result_ = -1;
        return;
    }
    checkActiveToResult();
    if (result_ >= 0)
    {
        setExit(true);
    }
}

void Menu::onPressedCancel()
{
    exitWithResult(-1);
}

void Menu::onEntrance()
{
    if (!checkAllNormal())
    {
        active_child_ = start_;
    }
    forceActiveChild();
}

void Menu::onExit()
{
    start_ = active_child_;
}

bool Menu::checkAllNormal()
{
    bool all_normal = true;
    for (auto c : childs_)
    {
        if (c->getVisible() && c->getState() != NodeNormal)
        {
            all_normal = false;
            break;
        }
    }
    return all_normal;
}

bool Menu::checkAllMouseNotIn()
{
    bool all_not_in = true;
    for (auto c : childs_)
    {
        if (c->getVisible() && c->mouseIn())
        {
            all_not_in = false;
            break;
        }
    }
    return all_not_in;
}

//void Menu::onPressedOK()
//{
//    pressToResult();
//    if (result_ >= 0)
//    {
//        setExit(true);
//    }
//}

MenuText::MenuText(std::vector<std::string> items) :
    MenuText()
{
    setStrings(items);
}

void MenuText::setStrings(std::vector<std::string> strings)
{
    strings_ = strings;

    clearChilds();
    int len = 0;
    int i = 0;
    for (auto& str : strings)
    {
        if (str.length() > len)
        {
            len = str.length();
        }
        auto b = std::make_shared<Button>();
        addChild(b, 0, i * 25);
        b->setText(str);
        i++;
    }
    w_ = 10 * len;
    h_ = 25 * strings.size();
    page_ = 0;
    layoutPage();

    childs_text_.clear();
    for (int i = 0; i < strings_.size(); i++)
    {
        childs_text_[strings_[i]] = childs_[i];
    }
}

// 长清单分页（2026-12-13，门派槽由 12 扩到 28：学武功菜单最多 29 项，一屏放不下）。
// 条目不超过一页时 layoutPage 什么都不做、寻路走 RunNode 原来的几何算法，短菜单行为不变。
// 超过一页时只显示当前页：上下键走到页边界即翻页，到头绕回另一端；返回上次的选中项时自动翻到它所在页。
void MenuText::layoutPage()
{
    if ((int)childs_.size() <= PAGE_ROWS) { return; }
    int rows = 0;
    for (int i = 0; i < (int)childs_.size(); i++)
    {
        bool shown = i / PAGE_ROWS == page_;
        childs_[i]->setVisible(shown);
        if (shown)
        {
            childs_[i]->setPosition(x_, y_ + rows * 25);    // 子节点是绝对坐标（父节点 setPosition 时整体平移），别写回相对原点
            rows++;
        }
    }
    h_ = 25 * rows;
}

int MenuText::findNextVisibleChild(int i0, Direct direct)
{
    if ((int)childs_.size() <= PAGE_ROWS)
    {
        return RunNode::findNextVisibleChild(i0, direct);
    }
    int step = (direct == DirectDown || direct == DirectRight) ? 1 : -1;
    int i1 = (i0 + step + (int)childs_.size()) % (int)childs_.size();
    page_ = i1 / PAGE_ROWS;
    layoutPage();
    return i1;
}

void MenuText::onEntrance()
{
    bool valid = start_ >= 0 && start_ < (int)childs_.size();
    page_ = (int)childs_.size() > PAGE_ROWS && valid ? start_ / PAGE_ROWS : 0;
    layoutPage();
    if ((int)childs_.size() > PAGE_ROWS && valid) { active_child_ = start_; }    // Menu::onEntrance 只在重入时把焦点放回 start_；分页时选中项必须落在它所在的页
    Menu::onEntrance();
}

std::string MenuText::getStringFromResult(int i)
{
    if (i >= 0 && i < strings_.size())
    {
        return strings_[i];
    }
    return "";
}

int MenuText::getResultFromString(std::string str)
{
    for (int i = 0; i < strings_.size(); i++)
    {
        if (str == strings_[i])
        {
            return i;
        }
    }
    return -1;
}
