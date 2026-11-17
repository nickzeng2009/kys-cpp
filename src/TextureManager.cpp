#include "TextureManager.h"
#include "Font.h"
#include "GameUtil.h"
#include "RunNode.h"
#include "Save.h"
#include "UIRenderer.h"
#include "filefunc.h"
#include "strfunc.h"

void TextureWarpper::setTex(Texture* t)
{
    destory();
    tex[0] = t;
    count = 1;
    loaded = true;
    Engine::getInstance()->getTextureSize(t, w, h);
}

void TextureWarpper::load()
{
    if (!loaded)
    {
        loaded = true;
        //LOG("Load texture {}, {}\n", group_info_->path, num_);
        if (group_info_->zip.opened())
        {
            tex[0] = Engine::getInstance()->loadImageFromMemory(group_info_->zip.readFile(std::to_string(num_) + group_info_->ext_));
        }
        else
        {
            tex[0] = Engine::getInstance()->loadImage(group_info_->path + "/" + std::to_string(num_) + group_info_->ext_);
        }
        if (tex[0])
        {
            count = 1;
        }
        else
        {
            for (int i = 0; i < TextureWarpper::SUB_TEXTURE_COUNT; i++)
            {
                if (group_info_->zip.opened())
                {
                    tex[i] = Engine::getInstance()->loadImageFromMemory(group_info_->zip.readFile(std::to_string(num_) + "_" + std::to_string(i) + group_info_->ext_));
                }
                else
                {
                    tex[i] = Engine::getInstance()->loadImage(group_info_->path + "/" + std::to_string(num_) + "_" + std::to_string(i) + group_info_->ext_);
                }
                if (tex[i] == nullptr)
                {
                    count = i;
                    break;
                }
            }
        }
        Engine::getInstance()->getTextureSize(tex[0], w, h);
        for (auto t : tex)
        {
            Engine::getInstance()->setTextureAlphaMod(t, BLENDMODE_BLEND);
        }
    }
}

void TextureWarpper::createWhiteTexture()
{
    if (group_info_ == nullptr) { return; }    // 占位 wrapper 无 zip 组信息
    if (tex_white == nullptr)
    {
        if (group_info_->zip.opened())
        {
            tex_white = Engine::getInstance()->loadImageFromMemory(group_info_->zip.readFile(std::to_string(num_) + group_info_->ext_), 1);
        }
        else
        {
            tex_white = Engine::getInstance()->loadImage(group_info_->path + "/" + std::to_string(num_) + group_info_->ext_, 1);
        }
    }
}

void TextureWarpper::destory()
{
    for (int i = 0; i < SUB_TEXTURE_COUNT; i++)
    {
        if (tex[i])
        {
            Engine::destroyTexture(tex[i]);
        }
    }
}

std::string TextureGroup::getFileContent(const std::string& filename)
{
    if (!inited_)
    {
        return "";
    }
    if (info_.zip.opened())
    {
        return info_.zip.readFile(filename);
    }
    else
    {
        return filefunc::readFileToString(info_.path + "/" + filename);
    }
}

void TextureGroup::init(const std::string& path, int load_from_path, int load_all)
{
    //纹理组信息
    if (!inited_)
    {
        inited_ = 1;
        info_.path = path;
        if (!load_from_path)
        {
            info_.zip.openRead(path + ".zip");
        }

        std::vector<std::string> files;
        if (info_.zip.opened())
        {
            files = info_.zip.getFileNames();
        }
        else
        {
            files = filefunc::getFilesInPath(info_.path);
        }

        int max_num = -1;
        std::string image_ext;
        bool mixed_image_formats = false;
        for (auto& f : files)
        {
            auto ext = strfunc::toLowerCase(filefunc::getFileExt(f));
            if (ext != "png" && ext != "webp")
            {
                continue;
            }
            if (image_ext.empty())
            {
                image_ext = ext;
            }
            else if (image_ext != ext)
            {
                mixed_image_formats = true;
                break;
            }
            auto name = filefunc::getFileMainNameWithoutPath(f);
            auto nums = strfunc::findNumbers<int>(name);
            if (!nums.empty())
            {
                max_num = (std::max)(max_num, nums[0]);
            }
        }
        if (mixed_image_formats)
        {
            LOG("Texture group {} mixes PNG and WebP files; use one image format per group\n", info_.path);
            return;
        }
        if (!image_ext.empty())
        {
            info_.ext_ = "." + image_ext;
        }

        group_.resize((std::max)(0, max_num + 1));
        for (int i = 0; i < group_.size(); i++)
        {
            group_[i] = new TextureWarpper();
            group_[i]->dx = 0;
            group_[i]->dy = 0;
            group_[i]->group_info_ = &info_;
            group_[i]->num_ = i;
        }

        std::string index_txt;
        if (info_.zip.opened())
        {
            index_txt = info_.zip.readFile("index.txt");
        }
        else
        {
            auto filename = info_.path + "/index.txt";
            if (filefunc::fileExist(filename))
            {
                index_txt = filefunc::readFileToString(filename);
            }
        }

        if (!index_txt.empty())
        {
            for (auto& line : strfunc::splitString(index_txt, "\n"))
            {
                strfunc::replaceAllSubStringRef(line, "\r", "");
                auto nums = strfunc::findNumbers<int>(line);
                if (nums.size() >= 3)
                {
                    int idx = nums[0];
                    if (idx >= 0 && idx < group_.size())
                    {
                        group_[idx]->dx = nums[1];
                        group_[idx]->dy = nums[2];
                    }
                }
            }
        }
        else
        {
            std::vector<short> offset;
            if (info_.zip.opened())
            {
                std::string index_ka = info_.zip.readFile("index.ka");
                offset.resize(index_ka.size() / 2);
                memcpy(offset.data(), index_ka.data(), offset.size() * 2);
            }
            else
            {
                filefunc::readFileToVector((info_.path + "/index.ka").c_str(), offset);
            }
            int n = (std::min)(int(group_.size()), int(offset.size() / 2));
            for (int i = 0; i < n; i++)
            {
                group_[i]->dx = offset[i * 2];
                group_[i]->dy = offset[i * 2 + 1];
            }
        }

        if (info_.zip.opened())
        {
            LOG("Load texture group from file: {}.zip, {} textures\n", info_.path, group_.size());
        }
        else
        {
            LOG("Load texture group from path: {}, {} textures\n", info_.path, group_.size());
        }
    }
    if (load_all)
    {
        for (int i = 0; i < group_.size(); i++)
        {
            group_[i]->load();
        }
    }
}

TextureManager::TextureManager()
{
    path_ = GameUtil::PATH() + "resource/";
}

TextureManager::~TextureManager()
{
    for (auto& m : map_)
    {
        for (auto& t : m.second.group_)
        {
            delete t;
        }
    }
}

TextureWarpper* TextureManager::getTexture(const std::string& path, int num)
{
    auto p = path_ + path;
    auto& v = getInstance()->map_[path];
    //纹理组信息
    if (getTextureGroupCount(path) == 0)
    {
        return nullptr;
    }
    //纹理信息
    if (num < 0 || num >= v.group_.size())
    {
        return nullptr;
    }
    auto& t = v.group_[num];
    if (t == nullptr)
    {
        //占位扩容产生的空洞，安全返回空
        return nullptr;
    }
    return t;
}

int TextureManager::getTextureGroupCount(const std::string& path)
{
    auto& v = getInstance()->map_[path];
    if (!v.inited_)
    {
        v.init(path_ + "/" + path, load_from_path_, load_all_);
    }
    return v.group_.size();
}

TextureGroup* TextureManager::getTextureGroup(const std::string& path)
{
    auto& v = getInstance()->map_[path];
    if (!v.inited_)
    {
        v.init(path_ + "/" + path, load_from_path_, load_all_);
    }
    return &v;
}

void TextureManager::renderTexture(TextureWarpper* tex, int x, int y, const RenderInfo& info, int w, int h)
{
    if (tex == nullptr) { return; }
    auto engine = Engine::getInstance();
    if (!UIRenderer::getInstance()->isExecuting()
        && engine->getRenderTarget() == engine->getMainTexture())
    {
        UIRenderer::getInstance()->drawTexture(tex, x, y, info, w, h);
        return;
    }
    tex->load();
    if (tex->tex[0] == nullptr) { return; }
    int rw = w;
    int rh = h;
    if (rw < 0)
    {
        rw = int(tex->w * info.zoom_x);
    }
    if (rh < 0)
    {
        rh = int(tex->h * info.zoom_y);
    }
    size_t i = 0;
    if (tex->count > 1)
    {
        int now = RunNode::getShowTimes();
        //此处同时模拟随机的水面和大场景的瀑布
        if (now == tex->prev_show)
        {
            //若本张图在一帧中再次出现则更换一个贴图
            i = rand() % tex->count;
        }
        else
        {
            //若本张图在一帧中首次出现则顺序贴图
            i = now % tex->count;
        }
        tex->prev_show = now;
    }

    Color c = info.c;
    c.a = info.alpha;
    Rect r = { x, y, rw, rh };
    if (info.color_v.empty() && info.brightness_v.empty())
    {
        engine->setColor(tex->tex[i], c);
        engine->renderTexture(tex->tex[i], r.x - tex->dx, r.y - tex->dy, r.w, r.h, info.angle);
    }
    else
    {
        engine->setColor(tex->tex[i], { 255, 255, 255, info.alpha });
        Rect r1 = { r.x - tex->dx, r.y - tex->dy, rw, rh };
        engine->renderTextureLight(tex->tex[i], nullptr, &r1, info.color_v, info.brightness_v, info.angle);
    }
    if (info.white)
    {
        tex->createWhiteTexture();
        engine->setColor(tex->tex_white, { 255, 255, 255, info.white });
        engine->renderTexture(tex->tex_white, r.x - tex->dx, r.y - tex->dy, r.w, r.h, info.angle);
    }
}

TextureWarpper* TextureManager::getPlaceholder(const std::string& path, int num)
{
    // 哨兵调用（空路径/负编号）恢复原先静默跳过语义，不走占位生成
    if (num < 0 || path.empty()) { return nullptr; }

    // 一期六派色：少林黄/武当蓝/华山青/明教红/丐帮褐/古墓紫，散人灰
    // M6 八派：峨嵋粉/全真青紫/神龙墨绿/雪山冷白/星宿橙/桃花桃红/白驼沙金/侠客亮金
    static const Color sect_colors[] = {
        { 230, 180, 40, 255 }, { 70, 110, 200, 255 }, { 60, 160, 140, 255 },
        { 200, 60, 50, 255 }, { 150, 110, 60, 255 }, { 140, 90, 170, 255 },
        { 235, 130, 170, 255 }, { 110, 130, 190, 255 }, { 40, 100, 90, 255 },
        { 225, 230, 240, 255 }, { 235, 140, 40, 255 }, { 240, 150, 160, 255 },
        { 210, 180, 110, 255 }, { 250, 210, 80, 255 },
    };
    Color c = { 128, 128, 128, 255 };
    std::string name = path + std::to_string(num);
    if (auto r = Save::getInstance()->getRole(num))
    {
        name = r->Name;
        if (r->SectID >= 0 && r->SectID < (int)std::size(sect_colors)) { c = sect_colors[r->SectID]; }
    }

    auto engine = Engine::getInstance();
    constexpr int W = 100, H = 120;
    // Engine 的裸纹理接口为 private，按 Engine.h 约定改用公开的按名接口（同场景类用法）
    std::string tex_name = "placeholder_" + path + std::to_string(num);
    engine->createRenderedTexture(tex_name, W, H);
    Texture* tex = engine->getTexture(tex_name);
    Texture* prev = engine->getRenderTarget();
    engine->setRenderTarget(tex);
    engine->fillColor(c, 0, 0, W, H);
    engine->fillColor({ 255, 255, 255, 255 }, 0, 0, W, 4);        // 四边白框
    engine->fillColor({ 255, 255, 255, 255 }, 0, H - 4, W, 4);
    engine->fillColor({ 255, 255, 255, 255 }, 0, 0, 4, H);
    engine->fillColor({ 255, 255, 255, 255 }, W - 4, 0, 4, H);
    // 按首字节判定 UTF-8 码点长度取姓名首字，避免把 3 字节中文截成非法序列
    size_t first_len = 1;
    if (!name.empty())
    {
        uint8_t b = (uint8_t)name[0];
        if (b >= 0xf0 && b <= 0xf7) { first_len = 4; }
        else if (b >= 0xe0 && b <= 0xef) { first_len = 3; }
        else if (b >= 0xc0 && b <= 0xdf) { first_len = 2; }
        if (first_len > name.size()) { first_len = name.size(); }
    }
    // renderText 立即画到当前渲染目标（占位纹理）；draw 是延迟队列，帧末才画到主画面
    Font::getInstance()->renderText(name.substr(0, first_len), 28, 22, H / 2 - 16, { 255, 255, 255, 255 }, 255);
    engine->setRenderTarget(prev);

    auto w = new TextureWarpper();
    w->setTex(tex);
    w->w = W; w->h = H; w->dx = 0; w->dy = 0;
    // 查找按 group_[num] 索引，必须存到 num 位置；组不够大时先扩容（空洞为 nullptr，getTexture 安全返回空）
    if (num >= 0)
    {
        auto& v = map_[path];
        if ((int)v.group_.size() <= num) { v.group_.resize(num + 1, nullptr); }
        v.group_[num] = w;
    }
    LOG("placeholder texture: {}/{}\n", path, num);
    return w;
}
