#pragma once

// Accessories configuration popup and its UI interactions.

// =============================================================================================
//  AccessoriesPopup — the configuration window opened from the gear button.
// =============================================================================================
// This is a plain CCLayer (not geode::Popup<...>) that draws its own background, title and
// close button using only vanilla, stable cocos2d/GD classes. Everything interactive lives in
// ONE single CCMenu (m_menu) — no nested sub-menus. This matters: cocos2d's touch dispatcher
// hands each touch to registered delegates in priority order, and delegates that share the same
// priority are checked in an order that depends on *when they were registered*, not on visual
// z-order. Multiple sibling CCMenus (like we had before) can end up racing against whatever
// GJGarageLayer already registered, which is exactly why clicks were landing on things behind
// the popup. A single menu with an explicitly elevated priority removes that ambiguity
// completely: our buttons are always asked first, full stop.
class AccessoriesPopup : public CCLayer, public TextInputDelegate {
protected:
    CCMenu* m_menu = nullptr;         // the one and only menu; everything interactive lives here
    CCNode* m_labels = nullptr;       // plain (non-interactive) text labels, kept separate for clarity
    SimplePlayer* m_preview = nullptr;
    SimplePlayer* m_preview2 = nullptr;
    CCNode* m_previewFront = nullptr; // accessories drawn in front of the preview icon
    CCNode* m_previewBack = nullptr;  // accessories drawn behind the preview icon
    CCNode* m_previewFront2 = nullptr;
    CCNode* m_previewBack2 = nullptr;
    CCLabelBMFont* m_editorTitle = nullptr;
    CCSprite* m_modeButtonBg[9] = { nullptr };
    CCTextInputNode* m_xInput = nullptr;
    CCTextInputNode* m_yInput = nullptr;
    CCTextInputNode* m_scaleInput = nullptr;
    CCTextInputNode* m_rotationInput = nullptr;

    std::string m_currentMode = "cube";
    std::string m_selectedFolder;
    std::string m_selectedPart;
    int m_folderPage = 0;
    int m_partPage = 0;

    // Small real scrollbar state for the folder/part lists.
    bool m_draggingScroll = false;
    bool m_draggingFolderScroll = true;
    float m_scrollDragStartY = 0.f;
    int m_scrollDragStartPage = 0;
    CCPoint m_windowOrigin = { 0.f, 0.f };

    static constexpr float kWinWidth = 520.f;
    static constexpr float kWinHeight = 292.f;

    // The catch-all's priority only needs to be WORSE (numerically larger) than CCMenu's
    // built-in default priority (kCCMenuHandlerPriority = -128), so every CCMenu — ours or
    // anything else's — always gets first refusal on a touch, and the catch-all only ever sees
    // touches nothing claimed. We deliberately do NOT try to raise CCMenu's own priority above
    // its default: CCMenu commonly hardcodes its touch-dispatcher registration priority
    // internally and may silently ignore a custom value, and getting this backwards would make
    // the catch-all swallow clicks meant for our own buttons — worse than the bug we're fixing.
    static constexpr int kCatcherTouchPriority = -64;

    bool init() override {
        if (!CCLayer::init()) return false;

        auto director = CCDirector::sharedDirector();
        auto visibleSize = director->getVisibleSize();
        auto visibleOrigin = director->getVisibleOrigin();
        CCPoint center = { visibleOrigin.x + visibleSize.width / 2.f, visibleOrigin.y + visibleSize.height / 2.f };

        // Full-screen click-catcher: consumes any touch that isn't over one of our own buttons,
        // so it can never reach GJGarageLayer (or anything else) behind the popup. Registered at
        // a priority just below our button menu, so buttons always get first refusal.
        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(kCatcherTouchPriority);

        // dim the background so the popup reads as modal
        auto dim = CCLayerColor::create({ 0, 0, 0, 150 });
        dim->setContentSize(visibleSize);
        dim->setPosition(visibleOrigin);
        this->addChild(dim, 0);

        CCPoint origin = { center.x - kWinWidth / 2.f, center.y - kWinHeight / 2.f };
        m_windowOrigin = origin;

        // window background — same fix as squareSprite(): a flat color fill instead of any
        // texture frame, so it can't ever render as a broken/missing texture. CCLayerColor's
        // default anchor point is bottom-left, so it's positioned at `origin`, not `center`.
        // Neutral gray panel with a light border, much closer to the original GD garage/editor
        // windows than the old blue-purple rectangle.
        auto border = CCLayerColor::create({ 15, 18, 30, 255 }, kWinWidth + 6.f, kWinHeight + 6.f);
        border->setPosition({ origin.x - 2.f, origin.y - 2.f });
        this->addChild(border, 1);
        auto bg = CCLayerColor::create({ 39, 42, 64, 250 }, kWinWidth, kWinHeight);
        bg->setPosition(origin);
        this->addChild(bg, 2);

        // Subtle top strip and bottom strip reproduce the layered panel look of GD windows
        // without depending on any sprite-sheet texture supplied by the current GDPS.
        auto titleStrip = CCLayerColor::create({ 25, 28, 48, 235 }, kWinWidth, 42.f);
        titleStrip->setPosition(origin + CCPoint{ 0.f, kWinHeight - 42.f });
        this->addChild(titleStrip, 3);
        auto separator = CCLayerColor::create({ 90, 150, 190, 170 }, kWinWidth - 18.f, 2.f);
        separator->setPosition(origin + CCPoint{ 9.f, kWinHeight - 44.f });
        this->addChild(separator, 3);

        m_labels = CCNode::create();
        m_labels->setPosition(origin);
        this->addChild(m_labels, 3);

        // The single menu. Its own position is `origin`, so every child button position below
        // can be written in the same "window-local" coordinates as before. CCMenu registers
        // itself with the touch dispatcher using its own default (high) priority automatically —
        // no custom priority needed here, and see the note on kCatcherTouchPriority above for why.
        m_menu = CCMenu::create();
        m_menu->setPosition(origin);
        this->addChild(m_menu, 4);

        auto title = CCLabelBMFont::create("Accessories", "bigFont.fnt");
        title->setScale(0.6f);
        title->setPosition({ kWinWidth / 2.f, kWinHeight - 20.f });
        m_labels->addChild(title);

        // close button (bottom-right of window title bar), built from proven-safe assets only
        auto closeBg = circleButtonSprite({ 190, 65, 65 }, 0.40f, true);
        auto closeLabel = CCLabelBMFont::create("X", "bigFont.fnt");
        closeLabel->setScale(0.62f);
        closeLabel->setPosition({ closeBg->getContentSize().width / 2.f, closeBg->getContentSize().height / 2.f });
        closeBg->addChild(closeLabel);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeBg, this, menu_selector(AccessoriesPopup::onClose));
        closeBtn->setPosition({ kWinWidth - 16.f, kWinHeight - 14.f });
        m_menu->addChild(closeBtn);

        buildUI();
        return true;
    }

    // A small helper: builds a square button with a text label centered on it and a fixed,
    // reliable hit box (the square sprite itself), used for every text-style button below so we
    // never again rely on a composite node like SimplePlayer for hit-testing.
    static CCMenuItemSpriteExtra* makeTextButton(std::string const& text, ccColor3B tint, float sizeScale, CCObject* target, SEL_MenuHandler sel) {
        auto bg = roundedButtonSprite(tint, sizeScale);
        if (!bg) return nullptr;
        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        if (!label) return nullptr;
        label->setScale(0.32f / sizeScale);
        label->setPosition({ bg->getContentSize().width / 2.f, bg->getContentSize().height / 2.f });
        label->setColor({ 255, 255, 255 });
        bg->addChild(label);
        return CCMenuItemSpriteExtra::create(bg, target, sel);
    }

    void buildUI() {
        AccessoryManager::get()->scanAccessories();

        // ---- dual preview: P1 and P2 are shown together in the editor. P2 uses the
        // same accessory configuration as P1, but its two player colors are swapped.
        m_preview = makeModeIcon(m_currentMode);
        m_preview->setScale(1.18f);
        m_preview->setPosition({ 215.f, 48.f });
        m_labels->addChild(m_preview, 5);

        m_previewBack = CCNode::create();
        m_previewBack->setScale(1.18f);
        m_previewBack->setPosition(m_preview->getPosition());
        m_labels->addChild(m_previewBack, 4);

        m_previewFront = CCNode::create();
        m_previewFront->setScale(1.18f);
        m_previewFront->setPosition(m_preview->getPosition());
        m_labels->addChild(m_previewFront, 6);

        m_preview2 = makeModeIcon(m_currentMode);
        m_preview2->setScale(1.18f);
        m_preview2->setPosition({ 315.f, 48.f });
        m_labels->addChild(m_preview2, 5);

        m_previewBack2 = CCNode::create();
        m_previewBack2->setScale(1.18f);
        m_previewBack2->setPosition(m_preview2->getPosition());
        m_labels->addChild(m_previewBack2, 4);

        m_previewFront2 = CCNode::create();
        m_previewFront2->setScale(1.18f);
        m_previewFront2->setPosition(m_preview2->getPosition());
        m_labels->addChild(m_previewFront2, 6);

        // ---- top row: gamemode buttons, each showing the player's real equipped icon —
        // twice as big as before. Doubling btnBg's own scale is enough on its own: `icon` is a
        // CHILD of btnBg, so it automatically renders twice as big too, without needing its own
        // scale touched (a child inherits its parent's scale on top of its own).
        // Mode selector: inactive modes are just the real GD icons on the panel; only the
        // selected mode gets the circular selector behind it. This removes the white square
        // tiles completely while preserving a generous touch target around every icon.
        float step = 54.f;
        float startX = kWinWidth / 2.f - step * 4.f;
        for (int i = 0; i < 9; i++) {
            auto hit = transparentHitSprite(58.f, 58.f);
            if (!hit) continue;

            auto selector = circleButtonSprite(
                m_currentMode == MODE_KEYS[i] ? ccColor3B{ 105, 105, 105 } : ccColor3B{ 100, 100, 100 },
                0.70f,
                m_currentMode == MODE_KEYS[i]
            );
            if (selector) {
                selector->setPosition({ hit->getContentSize().width / 2.f, hit->getContentSize().height / 2.f });
                hit->addChild(selector, -1);
                m_modeButtonBg[i] = selector;
            }

            auto icon = makeModeIcon(MODE_KEYS[i]);
            if (icon) {
                icon->setScale(0.64f);
                icon->setPosition({ hit->getContentSize().width / 2.f, hit->getContentSize().height / 2.f });
                hit->addChild(icon, 1);
            }

            auto btn = CCMenuItemSpriteExtra::create(hit, this, menu_selector(AccessoriesPopup::onSelectMode));
            btn->setTag(i);
            btn->setPosition({ startX + step * i, kModeRowY });
            m_menu->addChild(btn);
        }

        rebuildFolderList();
        rebuildPartsList();
        rebuildEditor();
        refreshPreview();
    }

public:
    static AccessoriesPopup* create() {
        auto ret = new AccessoriesPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void show() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (scene) scene->addChild(this, 10000);
    }

    void onClose(CCObject* sender) {
        this->removeFromParentAndCleanup(true);
    }

    void onAddFolder(CCObject*) {
        // Import a portable ZIP archive instead of asking the user to select a folder.
        geode::utils::file::FilePickOptions options;
        options.defaultPath = asp::fs::Path(AccessoryManager::get()->accessoriesRoot());
        options.filters.push_back({ "ZIP archives", { "*.zip" } });

        geode::WeakRef<AccessoriesPopup> self = this;
        geode::async::spawn(
            geode::utils::file::pick(geode::utils::file::PickMode::OpenFile, options),
            [self](geode::Result<std::optional<asp::fs::Path>> result) mutable {
                if (!result.isOk()) {
                    log::warn("Accessories: ZIP picker failed.");
                    return;
                }
                auto picked = result.unwrap();
                if (!picked) return;
                auto popup = self.lock();

                std::string importedName;
                std::string error;
                if (!AccessoryManager::get()->importAccessoryZip(picked->string(), importedName, error)) {
                    log::warn("Accessories: ZIP import failed: {}", error);
                    FLAlertLayer::create("Import failed", error.c_str(), "OK")->show();
                    return;
                }

                auto mgr = AccessoryManager::get();
                mgr->scanAccessories();
                if (!popup) return;
                popup->m_folderPage = 0;
                popup->m_partPage = 0;
                popup->m_selectedFolder = importedName;
                popup->m_selectedPart.clear();
                popup->rebuildFolderList();
                popup->rebuildPartsList();
                popup->rebuildEditor();
                popup->refreshPreview();
                FLAlertLayer::create("Imported", ("Accessory '" + importedName + "' was imported.").c_str(), "OK")->show();
            }
        );
    }

    void onExportSelected(CCObject*) {
        if (m_selectedFolder.empty()) {
            FLAlertLayer::create("Export", "Select an accessory folder first.", "OK")->show();
            return;
        }

        geode::utils::file::FilePickOptions options;
        options.defaultPath = asp::fs::Path(
            AccessoryManager::get()->accessoriesRoot() + PATH_SEP + m_selectedFolder + ".zip"
        );
        options.filters.push_back({ "ZIP archives", { "*.zip" } });
        std::string folderName = m_selectedFolder;

        geode::WeakRef<AccessoriesPopup> self = this;
        geode::async::spawn(
            geode::utils::file::pick(geode::utils::file::PickMode::SaveFile, options),
            [self, folderName](geode::Result<std::optional<asp::fs::Path>> result) mutable {
                if (!result.isOk()) {
                    log::warn("Accessories: ZIP save picker failed.");
                    return;
                }
                auto picked = result.unwrap();
                if (!picked) return;
                std::string outputPath = picked->string();
                if (outputPath.size() < 4 || outputPath.substr(outputPath.size() - 4) != ".zip")
                    outputPath += ".zip";

                std::string error;
                if (!AccessoryManager::get()->exportAccessoryZip(folderName, outputPath, error)) {
                    FLAlertLayer::create("Export failed", error.c_str(), "OK")->show();
                    return;
                }
                FLAlertLayer::create("Exported", "Accessory ZIP archive was saved.", "OK")->show();
            }
        );
    }

    // ---------------------------------------------------------------------------------------
    //  Layout: Parts list on the LEFT (wider — needs room for name + ON/OFF + Edit), Folders
    //  list on the RIGHT (narrower — just name + ON/OFF). Both support paging with </> buttons
    //  when there are more rows than fit, instead of raw touch-drag scrolling (which is fragile
    //  to get right with custom touch handling — see the notes on touch priority above).
    // ---------------------------------------------------------------------------------------
    static constexpr float kPartsColX = 10.f;
    static constexpr float kFolderColX = 342.f;
    static constexpr float kFolderColW = 154.f;

    // The top mode icons sit a little lower; the folder block is pulled slightly upward
    // and its rows are tighter, matching the compact GD-style layout.
    static constexpr float kModeRowY = kWinHeight - 59.f;
    static constexpr float kListTopY = 190.f;
    static constexpr float kPartsListTopY = 165.f;
    static constexpr float kRowH = 20.f;
    static constexpr int kPageSize = 5;

    static constexpr float kScrollTrackY = 142.f;
    static constexpr float kScrollTrackH = 78.f;
    static constexpr float kScrollTrackW = 7.f; // rows visible per page in each list (kept small so the
                                         // </> page controls have clear room above the editor panel)

    void clearMenuChildrenWithTagRange(int loTag, int hiTag) {
        if (!m_menu) return;

        std::vector<CCNode*> toRemove;
        for (CCNode* node : m_menu->getChildrenExt()) {
            if (node->getTag() >= loTag && node->getTag() <= hiTag) toRemove.push_back(node);
        }
        for (CCNode* node : toRemove) {
            node->removeFromParentAndCleanup(true);
        }

        if (m_labels) {
            std::vector<CCNode*> toRemoveLabels;
            for (CCNode* node : m_labels->getChildrenExt()) {
                if (node->getTag() >= loTag && node->getTag() <= hiTag) toRemoveLabels.push_back(node);
            }
            for (CCNode* node : toRemoveLabels) {
                node->removeFromParentAndCleanup(true);
            }
        }
    }

    // Draw a compact scrollbar beside a list. The thumb is draggable; clicking/dragging it
    // changes pages, while the actual list rows remain ordinary CCMenu buttons.
    void addListScrollbar(float x, float y, int page, int totalPages, int baseTag, bool folderList) {
        if (totalPages <= 1) return;

        auto track = CCLayerColor::create({ 15, 24, 42, 150 }, kScrollTrackW, kScrollTrackH);
        track->setPosition({ x, y });
        track->setTag(baseTag);
        m_labels->addChild(track);

        float travel = kScrollTrackH - 18.f;
        float t = totalPages <= 1 ? 0.f : (float)page / (float)(totalPages - 1);
        float thumbY = y + travel * (1.f - t);

        auto thumb = CCLayerColor::create({ 100, 180, 235, 220 }, kScrollTrackW, 18.f);
        thumb->setPosition({ x, thumbY });
        thumb->setTag(baseTag + 1);
        m_labels->addChild(thumb);

        auto count = CCLabelBMFont::create((std::to_string(page + 1) + "/" + std::to_string(totalPages)).c_str(), "bigFont.fnt");
        count->setScale(0.28f);
        count->setPosition({ x - 13.f, y - 9.f });
        count->setTag(baseTag + 2);
        m_labels->addChild(count);
    }

    // Tag ranges, so we can cleanly remove-and-rebuild each section without touching the others:

    //   1000-1999 : folder list buttons/labels
    //   2000-2999 : parts list buttons/labels
    //   3000-3999 : editor buttons/labels
    void rebuildFolderList() {
        clearMenuChildrenWithTagRange(1000, 1999);

        auto mgr = AccessoryManager::get();
        auto& folders = mgr->folders();

        auto header = CCLabelBMFont::create("Folders", "bigFont.fnt");
        header->setScale(0.42f);
        header->setAnchorPoint({ 0.f, 0.5f });
        header->setPosition({ kFolderColX - 28.f, kListTopY + 10.f });
        header->setTag(1000);
        m_labels->addChild(header);

        auto addFolderBtn = makeTextOnlyButton("+ ADD", ccColor3B{ 70, 175, 100 }, 0.28f,
            this, menu_selector(AccessoriesPopup::onAddFolder), 64.f, 25.f);
        addFolderBtn->setTag(1090);
        addFolderBtn->setAnchorPoint({ 0.f, 0.5f });
        addFolderBtn->setPosition({ kFolderColX + 54.f, kListTopY + 10.f });
        m_menu->addChild(addFolderBtn);

        auto exportBtn = makeTextOnlyButton("ZIP", ccColor3B{ 65, 135, 205 }, 0.28f,
            this, menu_selector(AccessoriesPopup::onExportSelected), 55.f, 25.f);
        exportBtn->setTag(1091);
        exportBtn->setAnchorPoint({ 0.f, 0.5f });
        exportBtn->setPosition({ kFolderColX + 122.f, kListTopY + 10.f });
        m_menu->addChild(exportBtn);

        if (folders.empty()) {
            auto hint = CCLabelBMFont::create("(empty - tap + ADD\nto import a ZIP)", "bigFont.fnt");
            hint->setScale(0.28f);
            hint->setAnchorPoint({ 0.f, 1.f });
            hint->setPosition({ kFolderColX, kListTopY });
            hint->setTag(1001);
            m_labels->addChild(hint);
            return;
        }

        int totalPages = (std::max)(1, (int)((folders.size() + kPageSize - 1) / kPageSize));
        if (m_folderPage >= totalPages) m_folderPage = totalPages - 1;
        if (m_folderPage < 0) m_folderPage = 0;
        int startIdx = m_folderPage * kPageSize;
        int endIdx = (std::min)((int)folders.size(), startIdx + kPageSize);

        for (int idx = startIdx; idx < endIdx; idx++) {
            auto& folder = folders[idx];
            float y = kListTopY - 2.f - (idx - startIdx) * 18.f;
            bool isSelected = (folder.name == m_selectedFolder);

            // Row button built from the same proven makeTextButton() pattern used everywhere
            // else in this popup (uniform-scale square sprite + compensated child label) —
            // deliberately NOT a CCScale9Sprite stretched via setContentSize, which is the
            // rendering path that was producing the broken/missing texture here before.
            auto rowBtn = makeTextOnlyButton(folder.name, isSelected ? ccColor3B{ 100, 205, 235 } : ccColor3B{ 235, 235, 235 }, 0.30f,
                this, menu_selector(AccessoriesPopup::onSelectFolder), 205.f, 28.f);
            rowBtn->setTag(1100 + idx);
            rowBtn->setAnchorPoint({ 0.f, 0.5f });
            rowBtn->setPosition({ kFolderColX, y });
            m_menu->addChild(rowBtn);

            bool visible = mgr->isFolderVisible(1, configModeKey(m_currentMode), folder.name);
            auto eyeBtn = makeTextOnlyButton(visible ? "ON" : "OFF", visible ? ccColor3B{ 85, 225, 125 } : ccColor3B{ 175, 175, 175 }, 0.28f,
                this, menu_selector(AccessoriesPopup::onToggleFolderVisible), 55.f, 28.f);
            eyeBtn->setTag(1200 + idx);
            eyeBtn->setPosition({ kFolderColX + kFolderColW - 10.f, y });
            m_menu->addChild(eyeBtn);
        }

        addListScrollbar(kFolderColX + kFolderColW + 2.f, kScrollTrackY, m_folderPage, totalPages, 1050, true);
    }

    void onFolderPrevPage(CCObject*) { m_folderPage--; rebuildFolderList(); }
    void onFolderNextPage(CCObject*) { m_folderPage++; rebuildFolderList(); }

    void onSelectFolder(CCObject* sender) {
        int idx = static_cast<CCNode*>(sender)->getTag() - 1100;
        auto& folders = AccessoryManager::get()->folders();
        if (idx < 0 || idx >= (int)folders.size()) return;
        m_selectedFolder = folders[idx].name;
        m_selectedPart.clear();
        m_partPage = 0;
        rebuildFolderList();
        rebuildPartsList();
        rebuildEditor();
    }

    void onToggleFolderVisible(CCObject* sender) {
        int idx = static_cast<CCNode*>(sender)->getTag() - 1200;
        auto& folders = AccessoryManager::get()->folders();
        if (idx < 0 || idx >= (int)folders.size()) return;
        bool cur = AccessoryManager::get()->isFolderVisible(1, configModeKey(m_currentMode), folders[idx].name);
        AccessoryManager::get()->setFolderVisible(1, configModeKey(m_currentMode), folders[idx].name, !cur);
        AccessoryManager::get()->save();
        rebuildFolderList();
        refreshPreview();
    }

    // ---------------------------------------------------------------------------------------
    //  Parts list — left column, for the currently selected folder.
    // ---------------------------------------------------------------------------------------
    void rebuildPartsList() {
        clearMenuChildrenWithTagRange(2000, 2999);

        auto header = CCLabelBMFont::create(
            m_selectedFolder.empty() ? "Parts (select a folder ->)" : ("Parts: " + m_selectedFolder).c_str(),
            "bigFont.fnt"
        );
        header->setScale(0.38f);
        header->setAnchorPoint({ 0.f, 0.5f });
        header->setPosition({ kPartsColX, kPartsListTopY + 8.f });
        header->setTag(2000);
        m_labels->addChild(header);

        auto folder = currentFolder();
        if (!folder) return;

        if (folder->parts.empty()) {
            auto hint = CCLabelBMFont::create("(no PNGs found here - check\nAccessories/<folder>/*.png\nor Accessories/<folder>/<part>/*.png)", "bigFont.fnt");
            hint->setScale(0.26f);
            hint->setAnchorPoint({ 0.f, 1.f });
            hint->setPosition({ kPartsColX, kPartsListTopY });
            hint->setTag(2001);
            m_labels->addChild(hint);
            return;
        }

        auto mgr = AccessoryManager::get();
        int totalPages = (std::max)(1, (int)((folder->parts.size() + kPageSize - 1) / kPageSize));
        if (m_partPage >= totalPages) m_partPage = totalPages - 1;
        if (m_partPage < 0) m_partPage = 0;
        int startIdx = m_partPage * kPageSize;
        int endIdx = (std::min)((int)folder->parts.size(), startIdx + kPageSize);

        for (int idx = startIdx; idx < endIdx; idx++) {
            auto& part = folder->parts[idx];
            auto& cfg = mgr->partConfig(1, configModeKey(m_currentMode), folder->name, part.name);
            float y = kPartsListTopY - (idx - startIdx) * kRowH;
            bool isEditing = (part.name == m_selectedPart);

            auto rowLabel = CCLabelBMFont::create(part.name.c_str(), "bigFont.fnt");
            rowLabel->setScale(0.40f);
            rowLabel->setAnchorPoint({ 0.f, 0.5f });
            rowLabel->setPosition({ kPartsColX, y });
            rowLabel->setTag(2100 + idx);
            m_labels->addChild(rowLabel);

            auto enableBtn = makeTextOnlyButton(cfg.enabled ? "ON" : "OFF", cfg.enabled ? ccColor3B{ 85, 225, 125 } : ccColor3B{ 175, 175, 175 }, 0.28f,
                this, menu_selector(AccessoriesPopup::onTogglePartEnabled), 55.f, 28.f);
            enableBtn->setTag(2200 + idx);
            enableBtn->setPosition({ kPartsColX + 190.f, y });
            m_menu->addChild(enableBtn);

            auto editBtn = makeTextOnlyButton(isEditing ? "EDITING" : "EDIT", isEditing ? ccColor3B{ 100, 205, 235 } : ccColor3B{ 220, 220, 220 }, 0.28f,
                this, menu_selector(AccessoriesPopup::onEditPart), 85.f, 28.f);
            editBtn->setTag(2300 + idx);
            editBtn->setPosition({ kPartsColX + 275.f, y });
            m_menu->addChild(editBtn);
        }

        addListScrollbar(330.f, kScrollTrackY, m_partPage, totalPages, 2050, false);
    }

    void onPartPrevPage(CCObject*) { m_partPage--; rebuildPartsList(); }
    void onPartNextPage(CCObject*) { m_partPage++; rebuildPartsList(); }

    void onTogglePartEnabled(CCObject* sender) {
        int idx = static_cast<CCNode*>(sender)->getTag() - 2200;
        auto folder = currentFolder();
        if (!folder || idx < 0 || idx >= (int)folder->parts.size()) return;
        auto& cfg = AccessoryManager::get()->partConfig(1, configModeKey(m_currentMode), folder->name, folder->parts[idx].name);
        cfg.enabled = !cfg.enabled;
        AccessoryManager::get()->save();
        rebuildPartsList();
        refreshPreview();
    }

    void onEditPart(CCObject* sender) {
        int idx = static_cast<CCNode*>(sender)->getTag() - 2300;
        auto folder = currentFolder();
        if (!folder || idx < 0 || idx >= (int)folder->parts.size()) return;
        m_selectedPart = folder->parts[idx].name;

        // Editing a part should make it visible right away — turn it (and its folder) on if
        // they weren't already, without touching position/scale/rotation so nothing you'd
        // already set gets reset. A never-touched part defaults to x=0, y=0, i.e. already
        // centered on the icon.
        auto mgr = AccessoryManager::get();
        auto& cfg = mgr->partConfig(1, configModeKey(m_currentMode), folder->name, m_selectedPart);
        cfg.enabled = true;
        mgr->setFolderVisible(1, configModeKey(m_currentMode), folder->name, true);
        mgr->save();

        rebuildFolderList();
        rebuildPartsList();
        rebuildEditor();
        refreshPreview();
    }


    // ---------------------------------------------------------------------------------------
    //  Editor — bottom strip, on its own semi-transparent panel. Each row shows the current
    //  value AND lets you nudge it with -/+ or type an exact number directly into the box. A
    //  never-touched part starts at X=0, Y=0 (dead center of the icon), Scale=1 (100%),
    //  Rotation=0° — those are the field defaults.
    // ---------------------------------------------------------------------------------------
    static constexpr float kEditorTitleY = 86.f;
    static constexpr float kEditorRow1Y = 57.f;
    static constexpr float kEditorRow2Y = 34.f;
    static constexpr float kEditorRow3Y = 11.f;
    static constexpr float kEditorPanelBottom = 2.f;
    static constexpr float kEditorPanelTop = 94.f;

    void rebuildEditor() {
        clearMenuChildrenWithTagRange(3000, 3999);
        m_xInput = m_yInput = m_scaleInput = m_rotationInput = nullptr;

        // Compact, three-column editor: X/Y on the left, both previews in the middle,
        // Scale/Rot on the right. Everything is aligned to the same row baselines.
        auto panelBg = CCLayerColor::create({ 5, 9, 18, 215 }, kWinWidth - 16.f, 90.f);
        panelBg->setPosition({ 8.f, 2.f });
        panelBg->setTag(3999);
        m_labels->addChild(panelBg, -1);

        std::string title = m_selectedPart.empty()
            ? "Select a part above, then tap Edit"
            : ("Editing: " + m_selectedPart);
        auto label = CCLabelBMFont::create(title.c_str(), "bigFont.fnt");
        label->setScale(0.40f);
        label->setAnchorPoint({ 0.f, 0.5f });
        label->setPosition({ 18.f, kEditorTitleY });
        label->setTag(3000);
        m_labels->addChild(label);

        // Player labels are display-only. There is intentionally no P1/P2 selection:
        // both previews use the same accessory configuration, while P2 swaps the two colors.
        auto makePlayerLabel = [&](const char* text, ccColor3B tint, CCPoint pos, int tag) {
            auto bg = roundedButtonSprite(tint, 0.78f);
            if (!bg) return;
            bg->setPosition(pos);
            bg->setTag(tag);
            m_labels->addChild(bg, 3);

            auto labelNode = CCLabelBMFont::create(text, "bigFont.fnt");
            if (!labelNode) return;
            labelNode->setScale(0.31f);
            labelNode->setColor({ 255, 255, 255 });
            labelNode->setPosition({
                bg->getContentSize().width / 2.f,
                bg->getContentSize().height / 2.f
            });
            bg->addChild(labelNode);
        };
        makePlayerLabel("P1", { 55, 165, 245 }, { 215.f, 78.f }, 3005);
        makePlayerLabel("P2", { 105, 120, 150 }, { 315.f, 78.f }, 3006);

        // Preview boxes are deliberately behind the actual SimplePlayer sprites.
        auto p1Box = CCLayerColor::create({ 18, 55, 92, 120 }, 78.f, 62.f);
        p1Box->setPosition({ 176.f, 17.f });
        p1Box->setTag(3070);
        m_labels->addChild(p1Box, -1);

        auto p2Box = CCLayerColor::create({ 45, 52, 70, 120 }, 78.f, 62.f);
        p2Box->setPosition({ 276.f, 17.f });
        p2Box->setTag(3071);
        m_labels->addChild(p2Box, -1);

        if (m_selectedPart.empty() || m_selectedFolder.empty()) return;

        auto& cfg = AccessoryManager::get()->partConfig(
            1, configModeKey(m_currentMode), m_selectedFolder, m_selectedPart
        );

        // Four value rows. The value field is centered exactly between its - and + buttons.
        // X/Y are nudged by 1.00; Scale by 0.10; Rotation by 5 degrees.
        addValueRow("X", cfg.x, 18.f, 56.f, 3010, m_xInput,
            menu_selector(AccessoriesPopup::onNudgeXMinus), menu_selector(AccessoriesPopup::onNudgeXPlus));
        addValueRow("Y", cfg.y, 18.f, 33.f, 3020, m_yInput,
            menu_selector(AccessoriesPopup::onNudgeYMinus), menu_selector(AccessoriesPopup::onNudgeYPlus));

        addValueRow("Scale", cfg.scale, 347.f, 56.f, 3030, m_scaleInput,
            menu_selector(AccessoriesPopup::onShrinkPart), menu_selector(AccessoriesPopup::onGrowPart));
        addValueRow("Rot", cfg.rotation, 347.f, 33.f, 3040, m_rotationInput,
            menu_selector(AccessoriesPopup::onRotateMinus), menu_selector(AccessoriesPopup::onRotatePlus));

        // One shared Front/Back control. It applies to the shared configuration used by both
        // player previews, so a second copy of the button would only be redundant.
        auto frontBtn = makeTextButton(cfg.front ? "Front" : "Back", { 55, 165, 245 }, 0.37f,
            this, menu_selector(AccessoriesPopup::onTogglePartFront));
        frontBtn->setTag(3001);
        frontBtn->setPosition({ 92.f, 10.f });
        m_menu->addChild(frontBtn);

        auto lockBtn = makeTextButton(cfg.lockRotation ? "Lock Rotation ✓" : "Lock Rotation",
            cfg.lockRotation ? ccColor3B{ 85, 190, 115 } : ccColor3B{ 105, 120, 145 }, 0.30f,
            this, menu_selector(AccessoriesPopup::onToggleLockRotation));
        lockBtn->setTag(3003);
        lockBtn->setPosition({ 205.f, 10.f });
        m_menu->addChild(lockBtn);

        auto resetBtn = makeTextButton("Reset", { 200, 65, 65 }, 0.37f,
            this, menu_selector(AccessoriesPopup::onResetPart));
        resetBtn->setTag(3002);
        resetBtn->setPosition({ 440.f, 10.f });
        m_menu->addChild(resetBtn);
    }

    void addValueRow(std::string const& name, float currentValue, float x, float y, int baseTag,
                      CCTextInputNode*& inputSlot, SEL_MenuHandler minusSel, SEL_MenuHandler plusSel) {
        // Label is intentionally a little farther left for the wider numeric group.
        auto nameLabel = CCLabelBMFont::create(name.c_str(), "bigFont.fnt");
        nameLabel->setScale(0.50f);
        nameLabel->setAnchorPoint({ 0.f, 0.5f });
        nameLabel->setPosition({ x, y });
        nameLabel->setTag(baseTag);
        m_labels->addChild(nameLabel);

        // The three controls share one exact center:
        // minus center = x+36, value center = x+86, plus center = x+136.
        // This makes the numeric field visually sit exactly between +/-.
        constexpr float buttonSize = 21.f;
        constexpr float valueW = 62.f;
        constexpr float valueH = 21.f;
        constexpr float center = 86.f;

        auto minusBtn = makeSquareTextButton("-", { 80, 115, 150 }, this, minusSel,
            buttonSize, 170.f);
        if (minusBtn) {
            minusBtn->setTag(baseTag + 2);
            minusBtn->setPosition({ x + 36.f, y });
            m_menu->addChild(minusBtn);
        }

        auto valueBg = CCLayerColor::create({ 4, 8, 17, 235 }, valueW, valueH);
        valueBg->setAnchorPoint({ 0.5f, 0.5f });
        valueBg->setPosition({ x + center, y });
        valueBg->setTag(baseTag + 4);
        m_labels->addChild(valueBg);

        char buf[32];
        snprintf(buf, sizeof(buf), "%.2f", currentValue);

        auto input = CCTextInputNode::create(valueW, valueH, buf, "bigFont.fnt");
        input->setString(buf);
        input->setDelegate(this);
        input->setScale(0.50f);
        input->setPosition({ x + center, y });
        input->setTag(baseTag + 1);
        m_labels->addChild(input);
        inputSlot = input;

        auto plusBtn = makeSquareTextButton("+", { 70, 150, 95 }, this, plusSel,
            buttonSize, 170.f);
        if (plusBtn) {
            plusBtn->setTag(baseTag + 3);
            plusBtn->setPosition({ x + 136.f, y });
            m_menu->addChild(plusBtn);
        }
    }

    // Fires whenever the user types in one of the X/Y/Scale/Rotation boxes. Only applies the
    // change once the box contains a fully-valid number (so typing "-", "1.", etc. mid-edit
    // doesn't get clobbered); anything else is just left for the user to keep typing.
    void textChanged(CCTextInputNode* node) override {
        auto cfg = selectedConfig();
        if (!cfg) return;

        std::string s = node->getString();
        if (s.empty()) return;
        char* end = nullptr;
        double val = strtod(s.c_str(), &end);
        if (!end || *end != '\0') return; // not a fully-typed valid number yet

        if (node == m_xInput) cfg->x = (float)val;
        else if (node == m_yInput) cfg->y = (float)val;
        else if (node == m_scaleInput) cfg->scale = clampFloat((float)val, 0.01f, 10.f);
        else if (node == m_rotationInput) {
            float r = (float)val;
            while (r > 180.f) r -= 360.f;
            while (r < -180.f) r += 360.f;
            cfg->rotation = r;
        } else {
            return;
        }

        AccessoryManager::get()->save();
        refreshPreview();
    }

    AccessoryPartConfig* selectedConfig() {
        if (m_selectedFolder.empty() || m_selectedPart.empty()) return nullptr;
        return &AccessoryManager::get()->partConfig(1, configModeKey(m_currentMode), m_selectedFolder, m_selectedPart);
    }

    void onTogglePartFront(CCObject*) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->front = !cfg->front;
        AccessoryManager::get()->save();
        rebuildEditor();
        refreshPreview();
    }

    void onToggleLockRotation(CCObject*) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->lockRotation = !cfg->lockRotation;
        AccessoryManager::get()->save();
        rebuildEditor();
        refreshPreview();
    }

    void onResetPart(CCObject*) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->x = 0.f; cfg->y = 0.f; cfg->scale = 1.f; cfg->rotation = 0.f; cfg->lockRotation = false;
        AccessoryManager::get()->save();
        rebuildEditor(); // refresh the displayed X/Y/Scale/Rotate values, not just the preview
        refreshPreview();
    }

    void onNudgeXMinus(CCObject*) { nudgePosition(-1.f, 0.f); }
    void onNudgeXPlus(CCObject*)  { nudgePosition(1.f, 0.f); }
    void onNudgeYMinus(CCObject*) { nudgePosition(0.f, -1.f); }
    void onNudgeYPlus(CCObject*)  { nudgePosition(0.f, 1.f); }
    void onShrinkPart(CCObject*)  { nudgeScale(-0.1f); }
    void onGrowPart(CCObject*)    { nudgeScale(0.1f); }
    void onRotateMinus(CCObject*) { nudgeRotation(-5.f); }
    void onRotatePlus(CCObject*)  { nudgeRotation(5.f); }

    void nudgePosition(float dx, float dy) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->x += dx;
        cfg->y += dy;
        AccessoryManager::get()->save();
        rebuildEditor(); // keep the X/Y text boxes in sync with the new value
        refreshPreview();
    }

    void nudgeScale(float delta) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->scale = clampFloat(cfg->scale + delta, 0.01f, 10.f);
        AccessoryManager::get()->save();
        rebuildEditor();
        refreshPreview();
    }

    void nudgeRotation(float delta) {
        auto cfg = selectedConfig();
        if (!cfg) return;
        cfg->rotation += delta;
        while (cfg->rotation > 180.f) cfg->rotation -= 360.f;
        while (cfg->rotation < -180.f) cfg->rotation += 360.f;
        AccessoryManager::get()->save();
        rebuildEditor();
        refreshPreview();
    }

    static float clampFloat(float v, float lo, float hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    AccessoryFolder* currentFolder() {
        auto& folders = AccessoryManager::get()->folders();
        for (auto& f : folders) if (f.name == m_selectedFolder) return &f;
        return nullptr;
    }

    // ---------------------------------------------------------------------------------------
    //  Mode row + preview refresh
    // ---------------------------------------------------------------------------------------
    void onSelectMode(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        if (tag < 0 || tag >= 9) return;
        m_currentMode = MODE_KEYS[tag];
        rebuildFolderList();
        rebuildPartsList();
        rebuildEditor();
        refreshPreview();
        rebuildModeHighlight();
    }

    // Re-tints the mode row so the currently selected mode is visibly highlighted, without
    // rebuilding the whole row (keeps the SimplePlayer icons alive/cheap to update).
    void rebuildModeHighlight() {
        for (int i = 0; i < 9; i++) {
            if (!m_modeButtonBg[i]) continue;
            m_modeButtonBg[i]->setOpacity(MODE_KEYS[i] == m_currentMode ? 255 : 0);
        }
    }

    void refreshPreview() {
        auto gm = GameManager::get();
        int iconId = iconIdForMode(gm, m_currentMode);

        // P1 preview.
        m_preview->updatePlayerFrame(iconId, modeKeyToIconType(m_currentMode));
        ccColor3B c1 = gm->colorForIdx(gm->getPlayerColor());
        ccColor3B c2 = gm->colorForIdx(gm->getPlayerColor2());
        m_preview->setColor(c1);
        m_preview->setSecondColor(c2);

        // P2 preview: exactly the same icon/accessory layout, with the two colors swapped.
        m_preview2->updatePlayerFrame(iconId, modeKeyToIconType(m_currentMode));
        m_preview2->setColor(c2);
        m_preview2->setSecondColor(c1);

        m_previewFront->removeAllChildren();
        m_previewBack->removeAllChildren();
        m_previewFront2->removeAllChildren();
        m_previewBack2->removeAllChildren();

        auto mgr = AccessoryManager::get();
        for (auto& folder : mgr->folders()) {
            if (!mgr->isFolderVisible(1, configModeKey(m_currentMode), folder.name)) continue;
            for (auto& part : folder.parts) {
                auto& cfg = mgr->partConfig(1, configModeKey(m_currentMode), folder.name, part.name);
                if (!cfg.enabled) continue;

                auto node1 = AccessoryPartNode::create(part, false);
                auto node2 = AccessoryPartNode::create(part, true);
                if (!node1 || !node2) {
                    if (node1) node1->removeFromParentAndCleanup(true);
                    if (node2) node2->removeFromParentAndCleanup(true);
                    continue;
                }

                node1->setPosition({ cfg.x, cfg.y });
                node1->setScale(cfg.scale);
                node1->setRotation(cfg.rotation);
                (cfg.front ? m_previewFront : m_previewBack)->addChild(node1);

                node2->setPosition({ cfg.x, cfg.y });
                node2->setScale(cfg.scale);
                node2->setRotation(cfg.rotation);
                (cfg.front ? m_previewFront2 : m_previewBack2)->addChild(node2);
            }
        }
    }

    // ---------------------------------------------------------------------------------------
    //  Full-screen click catcher: anything not claimed by m_menu lands here and is swallowed,
    //  so it can never reach whatever is behind the popup (e.g. GJGarageLayer's own buttons).
    // ---------------------------------------------------------------------------------------
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        CCPoint p = this->convertToNodeSpace(touch->getLocation());
        float lx = p.x - m_windowOrigin.x;
        float ly = p.y - m_windowOrigin.y;

        // Drag either list scrollbar. The scrollbar is intentionally outside the buttons,
        // so it never competes with row hit-testing.
        bool inTrackX = (lx >= 322.f && lx <= 340.f) ||
                        (lx >= kFolderColX + kFolderColW - 2.f && lx <= kFolderColX + kFolderColW + 14.f);
        bool inTrackY = (ly >= kScrollTrackY - 8.f && ly <= kScrollTrackY + kScrollTrackH + 8.f);

        if (inTrackX && inTrackY) {
            m_draggingScroll = true;
            m_draggingFolderScroll = lx > kFolderColX - 5.f;
            m_scrollDragStartY = ly;
            m_scrollDragStartPage = m_draggingFolderScroll ? m_folderPage : m_partPage;
            return true;
        }

        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
        if (!m_draggingScroll) return;

        CCPoint p = this->convertToNodeSpace(touch->getLocation());
        float ly = p.y - m_windowOrigin.y;
        float dy = ly - m_scrollDragStartY;

        int maxPage = 0;
        if (m_draggingFolderScroll) {
            auto& folders = AccessoryManager::get()->folders();
            maxPage = (std::max)(0, (int)((folders.size() + kPageSize - 1) / kPageSize) - 1);
        } else {
            auto folder = currentFolder();
            if (folder)
                maxPage = (std::max)(0, (int)((folder->parts.size() + kPageSize - 1) / kPageSize) - 1);
        }

        // One page per roughly 28px of thumb travel.
        int deltaPages = (int)std::round(-dy / 28.f);
        int page = (std::max)(0, (std::min)(maxPage, m_scrollDragStartPage + deltaPages));

        if (m_draggingFolderScroll && page != m_folderPage) {
            m_folderPage = page;
            rebuildFolderList();
        } else if (!m_draggingFolderScroll && page != m_partPage) {
            m_partPage = page;
            rebuildPartsList();
        }
    }

    void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
        m_draggingScroll = false;
    }
};
