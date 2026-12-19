#pragma once

// Gamemode helpers and reusable UI sprite/button helpers.

// =============================================================================================
//  Data model
// =============================================================================================

// The nine gamemode keys, in the order requested for the top row of buttons. This order also
// matches the IconType enum ordering (Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing, Jetpack).
static const char* MODE_KEYS[9] = {
    "cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing", "jetpack"
};

// Mode-row icons are rendered through SimplePlayer using the equipped icon and player colors.

// GD's PlayerObject has no dedicated "is jetpack" flag — per Geode's own binding docs, the only
// flight-related bools are m_isShip/m_isBird/m_isRobot/m_isSpider/m_isSwing (and friends);
// jetpack is just m_isShip == true with a different equipped icon. That means in real gameplay,
// getCurrentModeKey() (see the PlayerObject hook below) can only ever report "ship" while flying
// with a jetpack — it has no way to know it's specifically a jetpack. So the "jetpack" tab in the
// editor has to write to and read from the SAME storage bucket as "ship", or anything configured
// under "jetpack" would simply never apply in an actual level. The mode row still shows the
// correct jetpack icon (that part IS knowable, from GameManager's equipped-icon id), only the
// saved accessory settings are shared with ship.
static std::string configModeKey(std::string const& mode) {
    return mode == "jetpack" ? "ship" : mode;
}

static IconType modeKeyToIconType(const std::string& mode) {
    for (int i = 0; i < 9; i++) if (mode == MODE_KEYS[i]) return static_cast<IconType>(i);
    return IconType::Cube;
}

// Returns the icon ID the player currently has equipped for a given mode.
static int iconIdForMode(GameManager* gm, const std::string& mode) {
    if (mode == "cube")    return gm->getPlayerFrame();
    if (mode == "ship")    return gm->getPlayerShip();
    if (mode == "ball")    return gm->getPlayerBall();
    if (mode == "ufo")     return gm->getPlayerBird();
    if (mode == "wave")    return gm->getPlayerDart();
    if (mode == "robot")   return gm->getPlayerRobot();
    if (mode == "spider")  return gm->getPlayerSpider();
    if (mode == "swing")   return gm->getPlayerSwing();
    if (mode == "jetpack") return gm->getPlayerJetpack();
    return gm->getPlayerFrame();
}

// Builds a small SimplePlayer showing the player's real equipped icon + real colors for `mode`.
static SimplePlayer* makeModeIcon(const std::string& mode) {
    auto gm = GameManager::get();
    int iconId = iconIdForMode(gm, mode);
    auto sp = SimplePlayer::create(iconId);
    sp->updatePlayerFrame(iconId, modeKeyToIconType(mode));
    sp->setColor(gm->colorForIdx(gm->getPlayerColor()));
    sp->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
    return sp;
}

// A small solid-white texture we generate ourselves at runtime (never loaded from any GD
// spritesheet), cached and reused by every squareSprite() call below. It exists purely so
// squareSprite() can hand out real CCSprites: CCMenuItemSpriteExtra's click hit-testing is
// built around CCSprite and broke when squareSprite() briefly used CCLayerColor instead.
// UI textures are generated in memory. This avoids depending on optional GD sprite-frame
// names and, unlike the old square texture, gives the popup the rounded/circular look of the
// original Geometry Dash UI.
static CCTexture2D* makeUITexture(int w, int h, int radius, int border) {
    // IMPORTANT:
    // These are logical UI sprites. Do NOT multiply the bitmap dimensions by
    // CCDirector::getContentScaleFactor(). Geometry Dash/Cocos can change that
    // value when GDPS Switcher changes the game environment. Mixing a scaled
    // bitmap with a logical content size makes rounded controls render at a
    // fraction of their intended size (typically 1/2 or 1/4).
    //
    // Keep the generated texture strictly 1:1 with its logical size. Cocos2d
    // will handle the device framebuffer scale itself.
    w = (std::max)(1, w);
    h = (std::max)(1, h);
    radius = (std::max)(0, radius);
    border = (std::max)(0, border);

    struct CacheEntry { int w, h, radius, border; CCTexture2D* texture; };
    static std::vector<CacheEntry> cache;
    for (auto const& e : cache) {
        if (e.w == w && e.h == h && e.radius == radius && e.border == border)
            return e.texture;
    }

    int pw = w;
    int ph = h;
    int pr = (std::min)(radius, (std::min)(w, h) / 2);
    int pb = (std::min)(border, (std::min)(w, h) / 2);

    std::vector<unsigned char> pixels((size_t)pw * (size_t)ph * 4, 0);

    float left = (float)pb;
    float right = (float)pw - 1.f - pb;
    float top = (float)pb;
    float bottom = (float)ph - 1.f - pb;
    float r = (float)pr;

    for (int y = 0; y < ph; ++y) {
        for (int x = 0; x < pw; ++x) {
            float px = (float)x;
            float py = (float)y;
            float dx = 0.f;
            float dy = 0.f;

            if (px < left + r) dx = (left + r) - px;
            else if (px > right - r) dx = px - (right - r);
            if (py < top + r) dy = (top + r) - py;
            else if (py > bottom - r) dy = py - (bottom - r);

            float dist = std::sqrt(dx * dx + dy * dy);
            float alpha = 255.f;
            if (dist > r) {
                alpha = (std::max)(0.f, 255.f - (dist - r) * 255.f);
            }

            size_t i = ((size_t)y * (size_t)pw + (size_t)x) * 4;
            pixels[i + 0] = 255;
            pixels[i + 1] = 255;
            pixels[i + 2] = 255;
            pixels[i + 3] = (unsigned char)(std::min)(255.f, alpha);
        }
    }

    auto tex = new CCTexture2D();
    if (!tex->initWithData(
        pixels.data(), kCCTexture2DPixelFormat_RGBA8888,
        pw, ph, CCSizeMake((float)w, (float)h)
    )) {
        delete tex;
        return nullptr;
    }

    cache.push_back({ w, h, radius, border, tex });
    return tex;
}

// A completely transparent sprite used as a reliable CCMenuItemSpriteExtra hitbox.
// Unlike a white/colored rectangle, it contributes no visible pixels to the UI.
static CCSprite* transparentHitSprite(float w = 120.f, float h = 42.f) {
    int iw = (std::max)(1, (int)std::round(w));
    int ih = (std::max)(1, (int)std::round(h));

    // Same rule as makeUITexture(): keep the hit texture 1:1. A GDPS switch
    // must never change the logical size of our controls.
    struct HitEntry { int w, h; CCTexture2D* texture; };
    static std::vector<HitEntry> cache;
    for (auto const& e : cache) {
        if (e.w == iw && e.h == ih) {
            auto s = CCSprite::createWithTexture(e.texture);
            if (s) return s;
        }
    }

    std::vector<unsigned char> pixels((size_t)iw * (size_t)ih * 4, 0);
    auto tex = new CCTexture2D();
    if (!tex->initWithData(
        pixels.data(), kCCTexture2DPixelFormat_RGBA8888,
        iw, ih, CCSizeMake((float)iw, (float)ih)
    )) {
        delete tex;
        return nullptr;
    }

    cache.push_back({ iw, ih, tex });
    return CCSprite::createWithTexture(tex);
}

static CCSprite* roundedButtonSprite(ccColor3B tint = { 80, 90, 110 }, float scale = 1.f) {
    auto tex = makeUITexture(180, 54, 12, 1);
    if (!tex) return nullptr;
    auto s = CCSprite::createWithTexture(tex);
    if (!s) return nullptr;
    s->setColor(tint);
    s->setScale(scale);
    return s;
}

static CCSprite* circleButtonSprite(ccColor3B tint = { 100, 100, 100 }, float scale = 1.f, bool visible = true) {
    auto tex = makeUITexture(72, 72, 35, 1);
    if (!tex) return nullptr;
    auto s = CCSprite::createWithTexture(tex);
    if (!s) return nullptr;
    s->setColor(tint);
    s->setScale(scale);
    s->setOpacity(visible ? 255 : 0);
    return s;
}

// Small translucent GD-style control. The shape is intentionally subtle: it shows the
// button bounds without turning every label into a heavy rectangular tile.
static CCSprite* translucentButtonSprite(float w, float h, ccColor3B tint, float opacity = 85.f, float radius = 8.f) {
    int iw = (std::max)(1, (int)std::round(w));
    int ih = (std::max)(1, (int)std::round(h));
    auto tex = makeUITexture(iw, ih, (int)std::round(radius), 1);
    if (!tex) return nullptr;
    auto s = CCSprite::createWithTexture(tex);
    if (!s) return nullptr;
    s->setColor(tint);
    s->setOpacity((GLubyte)(std::max)(0.f, (std::min)(255.f, opacity)));
    return s;
}

static CCMenuItemSpriteExtra* makeSquareTextButton(
    std::string const& text, ccColor3B tint, CCObject* target, SEL_MenuHandler sel,
    float size = 32.f, float opacity = 120.f
) {
    auto bg = translucentButtonSprite(size, size, tint, opacity, 4.f);
    if (!bg) return nullptr;
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    if (!label) return nullptr;
    label->setScale(0.30f);
    label->setPosition({ size / 2.f, size / 2.f });
    label->setColor({ 255, 255, 255 });
    bg->addChild(label);
    return CCMenuItemSpriteExtra::create(bg, target, sel);
}

// Text-only GD-style control with a subtle translucent shape underneath.
// The shape is visible enough to show the clickable bounds, but stays lightweight like the
// buttons used throughout Geometry Dash.
static CCMenuItemSpriteExtra* makeTextOnlyButton(
    std::string const& text, ccColor3B color, float labelScale,
    CCObject* target, SEL_MenuHandler sel, float hitW = 120.f, float hitH = 34.f
) {
    auto hit = translucentButtonSprite(hitW, hitH, color, 72.f, 7.f);
    if (!hit) return nullptr;
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    if (!label) return nullptr;
    label->setScale(labelScale);
    label->setColor({ 245, 245, 245 });
    label->setPosition({ hit->getContentSize().width / 2.f, hit->getContentSize().height / 2.f });
    hit->addChild(label);
    return CCMenuItemSpriteExtra::create(hit, target, sel);
}

// Retained only for the close/legacy call sites. It is now a rounded control rather than a
// square texture, and it is never used for the mode icons or folder ON/OFF controls.
static CCSprite* squareSprite(ccColor3B tint = { 100, 100, 100 }) {
    return roundedButtonSprite(tint, 1.f);
}
