#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <array>
#include <algorithm>

using namespace geode::prelude;

// ---------------------------------------------------------------
//  THEME DATA
// ---------------------------------------------------------------
struct Theme {
    const char* name;
    const char* tag;
    ccColor3B top;
    ccColor3B bottom;
    ccColor3B accent;
};

static const std::array<Theme, 10> THEMES = {{
    {"NEBULA",     "Space / Galaxy",        {25, 10, 60},  {90, 40, 160},  {180, 120, 255}},
    {"ECLIPSE",    "Dark / Glow",           {10, 10, 14},  {40, 40, 55},   {255, 200, 60}},
    {"INFERNO X",  "Fire / Lava",           {60, 5, 0},    {200, 60, 0},   {255, 140, 0}},
    {"CYBER CITY", "Modern / Neon",         {10, 10, 40},  {0, 80, 120},   {0, 255, 230}},
    {"SYNTHESIS",  "Tech / Cyberpunk",      {30, 0, 50},   {0, 60, 90},    {255, 0, 200}},
    {"DEEP BLUE",  "Ocean / Underwater",    {0, 15, 50},   {0, 90, 160},   {0, 170, 255}},
    {"SOLARIS",    "Sun / Golden Glow",     {120, 60, 0},  {255, 180, 30}, {255, 230, 80}},
    {"VOIDSPACE",  "Void / Purple",         {8, 0, 20},    {60, 0, 100},   {160, 60, 255}},
    {"BLOODLUST",  "Red / Dark",            {15, 0, 0},    {100, 0, 10},   {220, 20, 40}},
    {"AETHER",     "Fantasy / Crystal",     {40, 20, 90},  {120, 220, 230},{190, 240, 255}},
}};

static const std::array<ccColor3B, 8> PALETTE = {{
    {255, 70, 70}, {255, 150, 40}, {255, 230, 60}, {80, 255, 120},
    {0, 230, 255}, {70, 120, 255}, {180, 90, 255}, {255, 90, 200},
}};

// ---------------------------------------------------------------
//  THEME STORE (save/load + apply)
// ---------------------------------------------------------------
namespace ThemeStore {
    inline int index() {
        return std::clamp(Mod::get()->getSavedValue<int>("theme-index", 0), 0, 9);
    }

    inline void setIndex(int i) {
        Mod::get()->setSavedValue<int>("theme-index", i);
        Mod::get()->setSavedValue<int>("accent-override", -1);
    }

    inline ccColor3B accent() {
        int o = Mod::get()->getSavedValue<int>("accent-override", -1);
        if (o >= 0) {
            return ccc3((o >> 16) & 255, (o >> 8) & 255, o & 255);
        }
        return THEMES[index()].accent;
    }

    inline void setAccent(ccColor3B c) {
        Mod::get()->setSavedValue<int>("accent-override", (c.r << 16) | (c.g << 8) | c.b);
    }

    inline void clearAccent() {
        Mod::get()->setSavedValue<int>("accent-override", -1);
    }

    inline ccColor3B mix(ccColor3B a, ccColor3B b, float t) {
        return ccc3(
            static_cast<GLubyte>(a.r + (b.r - a.r) * t),
            static_cast<GLubyte>(a.g + (b.g - a.g) * t),
            static_cast<GLubyte>(a.b + (b.b - a.b) * t)
        );
    }

    // tint the main menu background with the current theme
    inline void tintMenu(CCNode* menuLayer) {
        if (!menuLayer) return;
        auto const& t = THEMES[index()];
        if (auto bg = typeinfo_cast<CCSprite*>(menuLayer->getChildByID("main-menu-bg"))) {
            bg->setColor(mix(t.bottom, ccc3(255, 255, 255), 0.35f));
        }
    }

    inline void applyToMenu() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;
        if (auto menu = scene->getChildByType<MenuLayer>(0)) {
            tintMenu(menu);
        }
    }
}

// ---------------------------------------------------------------
//  THEME WINDOW (popup)
// ---------------------------------------------------------------
class ThemePopup : public Popup {
protected:
    static inline ThemePopup* s_instance = nullptr;

    CCLayerGradient* m_preview = nullptr;
    CCLayerColor* m_line = nullptr;
    CCLabelBMFont* m_status = nullptr;
    std::array<CCSprite*, 10> m_checks{};

    bool init() {
        if (!Popup::init(440.f, 290.f)) return false;

        s_instance = this;
        this->setTitle("Theme Selector");

        // popup size + origin (bottom-left), in m_mainLayer coordinates
        CCSize popupSize = m_bgSprite->getContentSize();
        CCPoint origin = m_bgSprite->getPosition() - CCPoint(popupSize.width / 2, popupSize.height / 2);

        // convert main-layer coords -> button-menu coords (so touches work)
        auto toMenu = [this](CCPoint p) {
            return m_buttonMenu->convertToNodeSpace(m_mainLayer->convertToWorldSpace(p));
        };

        float W = popupSize.width;
        float H = popupSize.height;

        // ---- preview bar (shows current theme gradient + accent line)
        m_preview = CCLayerGradient::create(ccc4(0, 0, 0, 255), ccc4(0, 0, 0, 255), ccp(1, 0));
        m_preview->setContentSize({W - 40.f, 14.f});
        m_preview->setPosition(origin + CCPoint(20.f, H - 52.f));
        m_mainLayer->addChild(m_preview);

        m_line = CCLayerColor::create(ccc4(255, 255, 255, 255), W - 40.f, 2.f);
        m_line->setPosition(origin + CCPoint(20.f, H - 56.f));
        m_mainLayer->addChild(m_line);

        // ---- theme cards (2 columns x 5 rows)
        const float cardW = 192.f, cardH = 30.f, gapX = 8.f, stepY = 34.f;
        const float firstY = H - 52.f - 8.f - cardH / 2;

        for (int i = 0; i < 10; i++) {
            auto const& t = THEMES[i];
            int row = i / 2, col = i % 2;

            auto node = CCNode::create();
            node->setContentSize({cardW, cardH});

            auto grad = CCLayerGradient::create(
                ccc4(t.top.r, t.top.g, t.top.b, 255),
                ccc4(t.bottom.r, t.bottom.g, t.bottom.b, 255),
                ccp(1, 0)
            );
            grad->setContentSize({cardW, cardH});
            node->addChild(grad);

            auto edge = CCLayerColor::create(ccc4(t.accent.r, t.accent.g, t.accent.b, 255), 4.f, cardH);
            node->addChild(edge);

            auto name = CCLabelBMFont::create(fmt::format("{}. {}", i + 1, t.name).c_str(), "bigFont.fnt");
            name->setScale(0.4f);
            name->setAnchorPoint({0.f, 0.5f});
            name->setPosition(10.f, cardH - 9.f);
            node->addChild(name);

            auto tag = CCLabelBMFont::create(t.tag, "chatFont.fnt");
            tag->setScale(0.55f);
            tag->setAnchorPoint({0.f, 0.5f});
            tag->setPosition(10.f, 8.f);
            tag->setColor(t.accent);
            node->addChild(tag);

            auto check = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
            check->setScale(0.6f);
            check->setPosition({cardW - 14.f, cardH / 2});
            node->addChild(check);
            m_checks[i] = check;

            auto btn = CCMenuItemSpriteExtra::create(node, this, menu_selector(ThemePopup::onTheme));
            btn->setTag(i);
            float cx = W / 2 + (col == 0 ? -1 : 1) * (cardW / 2 + gapX / 2);
            float cy = firstY - row * stepY;
            btn->setPosition(toMenu(origin + CCPoint(cx, cy)));
            m_buttonMenu->addChild(btn);
        }

        // ---- accent color row
        auto lbl = CCLabelBMFont::create("Accent", "goldFont.fnt");
        lbl->setScale(0.5f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition(origin + CCPoint(18.f, 40.f));
        m_mainLayer->addChild(lbl);

        for (int i = 0; i < 8; i++) {
            auto sw = CCNode::create();
            sw->setContentSize({20.f, 20.f});
            auto outline = CCLayerColor::create(ccc4(255, 255, 255, 255), 22.f, 22.f);
            outline->setPosition(-1.f, -1.f);
            sw->addChild(outline);
            auto fill = CCLayerColor::create(ccc4(PALETTE[i].r, PALETTE[i].g, PALETTE[i].b, 255), 20.f, 20.f);
            sw->addChild(fill);

            auto btn = CCMenuItemSpriteExtra::create(sw, this, menu_selector(ThemePopup::onSwatch));
            btn->setTag(i);
            btn->setPosition(toMenu(origin + CCPoint(95.f + i * 26.f, 40.f)));
            m_buttonMenu->addChild(btn);
        }

        auto resetSpr = ButtonSprite::create("Reset", "bigFont.fnt", "GJ_button_04.png", 0.6f);
        auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(ThemePopup::onReset));
        resetBtn->setPosition(toMenu(origin + CCPoint(W - 42.f, 40.f)));
        m_buttonMenu->addChild(resetBtn);

        // ---- status text
        m_status = CCLabelBMFont::create("", "chatFont.fnt");
        m_status->setScale(0.6f);
        m_status->setPosition(origin + CCPoint(W / 2, 14.f));
        m_mainLayer->addChild(m_status);

        this->refresh();
        return true;
    }

    void refresh() {
        int idx = ThemeStore::index();
        auto const& t = THEMES[idx];
        auto acc = ThemeStore::accent();

        m_preview->setStartColor(t.top);
        m_preview->setEndColor(t.bottom);
        m_line->setColor(acc);
        if (m_title) m_title->setColor(acc);

        for (int i = 0; i < 10; i++) {
            if (m_checks[i]) m_checks[i]->setVisible(i == idx);
        }

        m_status->setString(fmt::format("Active: {}  -  {}", t.name, t.tag).c_str());
        m_status->setColor(acc);

        ThemeStore::applyToMenu();
    }

    void onTheme(CCObject* sender) {
        ThemeStore::setIndex(static_cast<CCNode*>(sender)->getTag());
        this->refresh();
    }

    void onSwatch(CCObject* sender) {
        ThemeStore::setAccent(PALETTE[static_cast<CCNode*>(sender)->getTag()]);
        this->refresh();
    }

    void onReset(CCObject*) {
        ThemeStore::clearAccent();
        this->refresh();
    }

    void onClose(CCObject* sender) override {
        s_instance = nullptr;
        Popup::onClose(sender);
    }

public:
    ~ThemePopup() {
        if (s_instance == this) s_instance = nullptr;
    }

    static ThemePopup* create() {
        auto ret = new ThemePopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    // open if closed, close if open
    static void toggle() {
        if (s_instance) {
            s_instance->onClose(nullptr);
        } else if (auto p = ThemePopup::create()) {
            p->show();
        }
    }
};

// ---------------------------------------------------------------
//  MAIN MENU HOOK: adds the toggle button + applies saved theme
// ---------------------------------------------------------------
class $modify(ThemeMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        ThemeStore::tintMenu(this);

        auto spr = CircleButtonSprite::create(CCLabelBMFont::create("T", "bigFont.fnt"));
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ThemeMenuLayer::onThemeButton));
        btn->setID("theme-window-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }

    void onThemeButton(CCObject*) {
        ThemePopup::toggle();
    }
};
