#include "include/ui/mainwindow.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

#include "include/configs/generate.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/database/SettingsRepo.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/SettingsService.h"
#include "include/global/CountryHelper.hpp"
#include "include/global/ExitLookup.hpp"
#include "include/global/RunningProfiles.hpp"
#include "include/global/Utils.hpp"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/utils/ThemedIcon.hpp"
#include "include/ui/widget/DataView.hpp"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/widget/ToggleSwitch.hpp"

namespace {
    QPushButton *makeNavButton(const QString &text, const QString &iconName, QWidget *parent) {
        auto *btn = new QPushButton(QStringLiteral("  ") + text, parent);
        btn->setCheckable(true);
        btn->setFlat(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setMinimumHeight(34);
        btn->setIconSize(QSize(16, 16));
        if (!iconName.isEmpty()) {
            btn->setIcon(ThemedIcon(iconName));
        }
        btn->setProperty("modernNav", true);
        return btn;
    }

    QToolButton *makeToolbarPill(const QString &text, QWidget *parent, bool accent = false) {
        auto *btn = new QToolButton(parent);
        btn->setText(text);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        btn->setProperty("modernPill", true);
        if (accent) btn->setProperty("accent", true);
        return btn;
    }

    QPushButton *makeActionCard(const QString &title, const QString &subtitle, QWidget *parent) {
        auto *btn = new QPushButton(parent);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setProperty("modernCardBtn", true);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setMinimumHeight(62);

        auto *lay = new QVBoxLayout(btn);
        lay->setContentsMargins(14, 10, 14, 10);
        lay->setSpacing(3);

        auto *titleLbl = new QLabel(title, btn);
        titleLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        QFont tf = titleLbl->font();
        tf.setBold(true);
        titleLbl->setFont(tf);
        lay->addWidget(titleLbl);

        if (!subtitle.isEmpty()) {
            auto *subLbl = new QLabel(subtitle, btn);
            subLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
            subLbl->setProperty("colorRole", "muted");
            QFont sf = subLbl->font();
            if (sf.pointSize() > 9) sf.setPointSize(sf.pointSize() - 1);
            subLbl->setFont(sf);
            subLbl->setWordWrap(true);
            lay->addWidget(subLbl);
        }
        return btn;
    }

    QFrame *makeSwitchRow(const QString &labelText, ToggleSwitch *&outSwitch, QWidget *parent, bool pillStyle = false) {
        auto *frame = new QFrame(parent);
        frame->setProperty(pillStyle ? "modernSwitchPill" : "modernCard", true);
        if (pillStyle) frame->setFixedHeight(34);
        auto *lay = new QHBoxLayout(frame);
        lay->setContentsMargins(pillStyle ? 10 : 12, pillStyle ? 4 : 8, pillStyle ? 10 : 12, pillStyle ? 4 : 8);
        lay->setSpacing(8);
        auto *lbl = new QLabel(labelText, frame);
        outSwitch = new ToggleSwitch(frame);
        lay->addWidget(lbl);
        if (!pillStyle) lay->addStretch();
        lay->addWidget(outSwitch);
        return frame;
    }

    void repolish(QWidget *w) {
        if (!w) return;
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
    }
}

void MainWindow::setupModernUi() {
    auto *legacyRoot = centralWidget();
    auto *modernRoot = new QWidget(this);
    modernRoot->setObjectName(QStringLiteral("modernRoot"));

    // Preserve legacy container hidden so all hidden QActions/QMenus/CommandPalette hosts remain alive.
    if (legacyRoot) {
        legacyRoot->setParent(modernRoot);
        legacyRoot->hide();
    }

    auto *rootLayout = new QHBoxLayout(modernRoot);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ======================== LEFT SIDEBAR ========================
    auto *sidebar = new QFrame(modernRoot);
    sidebar->setObjectName(QStringLiteral("modernSidebar"));
    sidebar->setFixedWidth(212);
    auto *sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(12, 12, 12, 12);
    sideLay->setSpacing(4);

    // Brand row + Command Palette trigger
    auto *brandRow = new QHBoxLayout();
    brandRow->setContentsMargins(2, 0, 2, 8);
    brandRow->setSpacing(8);

    auto *brandBadge = new QLabel(QStringLiteral("T"), sidebar);
    brandBadge->setObjectName(QStringLiteral("modernBrandBadge"));
    brandBadge->setFixedSize(28, 28);
    brandBadge->setAlignment(Qt::AlignCenter);

    auto *brandTitle = new QLabel(QStringLiteral("Thronium"), sidebar);
    QFont brandFont = brandTitle->font();
    brandFont.setBold(true);
    brandFont.setPointSize(brandFont.pointSize() + 1);
    brandTitle->setFont(brandFont);

    auto *cmdBtn = makeToolbarPill(QStringLiteral("Ctrl+K"), sidebar);
    cmdBtn->setToolTip(tr("Search Settings & Commands (Ctrl+K)"));
    connect(cmdBtn, &QToolButton::clicked, this, &MainWindow::showCommandPalette);

    brandRow->addWidget(brandBadge);
    brandRow->addWidget(brandTitle, 1);
    brandRow->addWidget(cmdBtn);
    sideLay->addLayout(brandRow);

    // Navigation items (using bundled Lucide icon names)
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    auto *navProfiles    = makeNavButton(tr("Profiles"),    QStringLiteral("folders"),            sidebar);
    auto *navConnections = makeNavButton(tr("Connections"), QStringLiteral("arrow-left-right"),   sidebar);
    auto *navTraffic     = makeNavButton(tr("Traffic Graph"), QStringLiteral("sliders-horizontal"), sidebar);
    auto *navLogs        = makeNavButton(tr("Logs"),        QStringLiteral("menu"),               sidebar);
    auto *navRouting     = makeNavButton(tr("Routing"),     QStringLiteral("route"),              sidebar);
    auto *navTools       = makeNavButton(tr("Tools"),       QStringLiteral("wrench"),             sidebar);
    auto *navSettings    = makeNavButton(tr("Settings"),    QStringLiteral("settings"),           sidebar);

    const QList<QPushButton*> navButtons = {
        navProfiles, navConnections, navTraffic, navLogs, navRouting, navTools, navSettings
    };
    for (int i = 0; i < navButtons.size(); ++i) {
        m_navGroup->addButton(navButtons[i], i);
        if (i < 6) sideLay->addWidget(navButtons[i]);
    }
    navProfiles->setChecked(true);

    sideLay->addStretch(1);
    sideLay->addWidget(navSettings);

    // Compact bottom status card (Inbound + live speed)
    auto *statusCard = new QFrame(sidebar);
    statusCard->setProperty("modernCard", true);
    auto *statusLay = new QVBoxLayout(statusCard);
    statusLay->setContentsMargins(10, 8, 10, 8);
    statusLay->setSpacing(4);

    ui->label_inbound->setParent(statusCard);
    ui->label_inbound->setWordWrap(true);
    ui->label_inbound->setProperty("colorRole", "muted");
    ui->label_speed->setParent(statusCard);
    ui->label_speed->setWordWrap(true);
    statusLay->addWidget(ui->label_inbound);
    statusLay->addWidget(ui->label_speed);
    sideLay->addWidget(statusCard);

    rootLayout->addWidget(sidebar);

    // ======================== RIGHT MAIN COLUMN ========================
    auto *mainCol = new QWidget(modernRoot);
    auto *mainLay = new QVBoxLayout(mainCol);
    mainLay->setContentsMargins(0, 0, 0, 0);
    mainLay->setSpacing(0);

    // ---------------- TOP CONNECTION HEADER ----------------
    auto *header = new QFrame(mainCol);
    header->setObjectName(QStringLiteral("modernHeader"));
    auto *headerLay = new QHBoxLayout(header);
    headerLay->setContentsMargins(16, 10, 16, 10);
    headerLay->setSpacing(12);

    m_connectBtn = new QPushButton(tr("Connect"), header);
    m_connectBtn->setObjectName(QStringLiteral("modernConnectBtn"));
    m_connectBtn->setCursor(Qt::PointingHandCursor);
    m_connectBtn->setFocusPolicy(Qt::NoFocus);
    m_connectBtn->setMinimumHeight(36);
    m_connectBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_connectBtn, &QPushButton::clicked, ui->toolButton_startstop, &QAbstractButton::click);
    connect(m_connectBtn, &QWidget::customContextMenuRequested, this, [this] { show_startstop_menu(); });
    headerLay->addWidget(m_connectBtn);

    auto *infoCol = new QVBoxLayout();
    infoCol->setContentsMargins(0, 0, 0, 0);
    infoCol->setSpacing(2);

    ui->label_running->setParent(header);
    QFont runFont = ui->label_running->font();
    runFont.setBold(true);
    ui->label_running->setFont(runFont);
    infoCol->addWidget(ui->label_running);

    auto *metaRow = new QHBoxLayout();
    metaRow->setContentsMargins(0, 0, 0, 0);
    metaRow->setSpacing(6);

    m_exitIpBtn = new QToolButton(header);
    m_exitIpBtn->setObjectName(QStringLiteral("modernExitIpBtn"));
    m_exitIpBtn->setCursor(Qt::PointingHandCursor);
    m_exitIpBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_exitIpBtn->setText(tr("Exit IP: —"));
    m_exitIpBtn->setToolTip(tr("Click to copy exit IP (or detect if unknown)"));
    connect(m_exitIpBtn, &QToolButton::clicked, this, [this] {
        const auto running = runningSnapshot();
        QString ip;
        if (running) {
            ip = !running->runningExitIp.isEmpty() ? running->runningExitIp : running->ip_out;
        }
        if (ip.isEmpty()) {
            triggerActiveExitIpLookup();
            return;
        }
        if (auto *cb = QApplication::clipboard()) cb->setText(ip);
        QToolTip::showText(QCursor::pos(), tr("Copied: %1").arg(ip), m_exitIpBtn);
    });

    m_exitIpRefreshBtn = new QToolButton(header);
    m_exitIpRefreshBtn->setProperty("modernSubtle", true);
    m_exitIpRefreshBtn->setCursor(Qt::PointingHandCursor);
    m_exitIpRefreshBtn->setText(QStringLiteral("↻"));
    m_exitIpRefreshBtn->setToolTip(tr("Refresh exit IP and geo-location"));
    connect(m_exitIpRefreshBtn, &QToolButton::clicked, this, &MainWindow::triggerActiveExitIpLookup);

    auto *sepDot = new QLabel(QStringLiteral("·"), header);
    sepDot->setProperty("colorRole", "muted");

    m_routePillBtn = new QToolButton(header);
    m_routePillBtn->setObjectName(QStringLiteral("modernRouteBtn"));
    m_routePillBtn->setCursor(Qt::PointingHandCursor);
    m_routePillBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_routePillBtn->setToolTip(tr("Open routing profiles"));
    connect(m_routePillBtn, &QToolButton::clicked, this, [this] { switchModernPage(4); });

    metaRow->addWidget(m_exitIpBtn);
    metaRow->addWidget(m_exitIpRefreshBtn);
    metaRow->addWidget(sepDot);
    metaRow->addWidget(m_routePillBtn);
    metaRow->addStretch(1);
    infoCol->addLayout(metaRow);

    headerLay->addLayout(infoCol, 1);

    // TUN & System Proxy pill switches
    auto *tunPill = makeSwitchRow(tr("TUN"), m_tunSwitch, header, true);
    connect(m_tunSwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setTun(checked);
    });

    auto *proxyPill = makeSwitchRow(tr("System proxy"), m_sysProxySwitch, header, true);
    connect(m_sysProxySwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setSystemProxy(checked);
    });

    headerLay->addWidget(tunPill);
    headerLay->addWidget(proxyPill);

    mainLay->addWidget(header);

    // ---------------- STACKED CONTENT PAGES ----------------
    m_navStack = new QStackedWidget(mainCol);

    // === PAGE 0: PROFILES ===
    auto *pageProfiles = new QWidget(m_navStack);
    auto *profLay = new QVBoxLayout(pageProfiles);
    profLay->setContentsMargins(14, 12, 14, 12);
    profLay->setSpacing(8);

    auto *profToolbar = new QHBoxLayout();
    profToolbar->setContentsMargins(0, 0, 0, 0);
    profToolbar->setSpacing(6);

    auto *searchEdit = new QLineEdit(pageProfiles);
    searchEdit->setPlaceholderText(tr("Filter profiles..."));
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setMinimumWidth(180);
    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        nameFilterString = text;
        applyProfileFilters();
    });

    auto *addBtn = makeToolbarPill(tr("+ Add"), pageProfiles, true);
    auto *addMenu = new QMenu(addBtn);
    addMenu->addAction(ui->menu_add_from_input);
    addMenu->addAction(ui->menu_add_from_clipboard);
    addMenu->addAction(ui->actionAdd_profile_from_File);
    addMenu->addAction(ui->menu_scan_qr);
    addMenu->addSeparator();
    addMenu->addAction(ui->menu_add_subscription);
    addBtn->setMenu(addMenu);
    addBtn->setPopupMode(QToolButton::InstantPopup);

    auto *updateSubBtn = makeToolbarPill(tr("Update"), pageProfiles);
    updateSubBtn->setToolTip(tr("Update current subscription (Ctrl+U)"));
    connect(updateSubBtn, &QToolButton::clicked, ui->menu_update_subscription, &QAction::trigger);

    auto *urlTestBtn = makeToolbarPill(tr("URL test"), pageProfiles);
    urlTestBtn->setToolTip(tr("URL test current group (Ctrl+Shift+G)"));
    connect(urlTestBtn, &QToolButton::clicked, ui->actionUrl_Test_Group, &QAction::trigger);

    auto *exitIpTestBtn = makeToolbarPill(tr("Exit IP"), pageProfiles);
    exitIpTestBtn->setToolTip(tr("Resolve exit IP and country for group"));
    connect(exitIpTestBtn, &QToolButton::clicked, ui->actionResolve_Out_IP, &QAction::trigger);

    auto *moreTestBtn = makeToolbarPill(tr("Test") + QStringLiteral(" ▾"), pageProfiles);
    moreTestBtn->setMenu(ui->menu_test_group);
    moreTestBtn->setPopupMode(QToolButton::InstantPopup);

    auto *cleanupBtn = makeToolbarPill(tr("Clean up") + QStringLiteral(" ▾"), pageProfiles);
    cleanupBtn->setMenu(ui->menu_clean_up);
    cleanupBtn->setPopupMode(QToolButton::InstantPopup);

    auto *groupsMenuBtn = makeToolbarPill(tr("Groups") + QStringLiteral(" ▾"), pageProfiles);
    groupsMenuBtn->setMenu(ui->menuTesting);
    groupsMenuBtn->setPopupMode(QToolButton::InstantPopup);

    auto *programMenuBtn = makeToolbarPill(QStringLiteral("⋯"), pageProfiles);
    programMenuBtn->setToolTip(tr("Program"));
    programMenuBtn->setMenu(ui->menu_program);
    programMenuBtn->setPopupMode(QToolButton::InstantPopup);

    profToolbar->addWidget(searchEdit, 1);
    profToolbar->addWidget(urlTestBtn);
    profToolbar->addWidget(exitIpTestBtn);
    profToolbar->addWidget(moreTestBtn);
    profToolbar->addWidget(cleanupBtn);
    profToolbar->addWidget(updateSubBtn);
    profToolbar->addWidget(groupsMenuBtn);
    profToolbar->addWidget(addBtn);
    profToolbar->addWidget(programMenuBtn);
    profLay->addLayout(profToolbar);

    ui->data_view->setParent(pageProfiles);
    ui->data_view->setMaximumHeight(96);
    profLay->addWidget(ui->data_view);

    ui->tabWidget->setParent(pageProfiles);
    profLay->addWidget(ui->tabWidget, 1);

    m_navStack->addWidget(pageProfiles);

    // === PAGE 1: CONNECTIONS ===
    m_pageConnections = new QWidget(m_navStack);
    auto *connLay = new QVBoxLayout(m_pageConnections);
    connLay->setContentsMargins(14, 12, 14, 12);
    connLay->setSpacing(8);
    ui->connections_tab->setParent(m_pageConnections);
    ui->connections_tab->show();
    connLay->addWidget(ui->connections_tab, 1);
    m_navStack->addWidget(m_pageConnections);

    // === PAGE 2: TRAFFIC & RUNTIME STATS ===
    auto *pageTraffic = new QWidget(m_navStack);
    auto *trafLay = new QVBoxLayout(pageTraffic);
    trafLay->setContentsMargins(14, 12, 14, 12);
    trafLay->setSpacing(8);
    auto *trafSplitter = new QSplitter(Qt::Vertical, pageTraffic);
    ui->graph_tab->setParent(trafSplitter);
    ui->graph_tab->show();
    ui->runtime_tab->setParent(trafSplitter);
    ui->runtime_tab->show();
    trafSplitter->setStretchFactor(0, 3);
    trafSplitter->setStretchFactor(1, 2);
    trafLay->addWidget(trafSplitter, 1);
    m_navStack->addWidget(pageTraffic);

    // === PAGE 3: LOGS ===
    auto *pageLogs = new QWidget(m_navStack);
    auto *logsLay = new QVBoxLayout(pageLogs);
    logsLay->setContentsMargins(14, 12, 14, 12);
    logsLay->setSpacing(8);
    ui->Logs->setParent(pageLogs);
    ui->Logs->show();
    if (ui->logToolbar) {
        ui->logToolbar->show();
        if (logJumpLatestButton && ui->logToolbarLayout) {
            logJumpLatestButton->setParent(ui->logToolbar);
            logJumpLatestButton->setProperty("modernPill", true);
            ui->logToolbarLayout->addWidget(logJumpLatestButton);
        }
    }
    logsLay->addWidget(ui->Logs, 1);
    m_navStack->addWidget(pageLogs);

    // === PAGE 4: ROUTING ===
    auto *pageRouting = new QWidget(m_navStack);
    auto *routeOuter = new QVBoxLayout(pageRouting);
    routeOuter->setContentsMargins(14, 12, 14, 12);
    routeOuter->setSpacing(10);

    auto *routeHeader = new QHBoxLayout();
    auto *routeTitle = new QLabel(tr("Routing Profiles"), pageRouting);
    QFont secFont = routeTitle->font();
    secFont.setBold(true);
    secFont.setPointSize(secFont.pointSize() + 1);
    routeTitle->setFont(secFont);

    auto *btnRuleTest = makeToolbarPill(tr("Route lookup"), pageRouting);
    connect(btnRuleTest, &QToolButton::clicked, ui->actionRule_Tester, &QAction::trigger);
    auto *btnUpdateRules = makeToolbarPill(tr("Update rule-sets"), pageRouting);
    connect(btnUpdateRules, &QToolButton::clicked, ui->actionUpdate_Rule_Sets, &QAction::trigger);
    auto *btnEditRoute = makeToolbarPill(tr("Edit current profile"), pageRouting);
    connect(btnEditRoute, &QToolButton::clicked, ui->menu_edit_route, &QAction::trigger);
    auto *btnNetSettings = makeToolbarPill(tr("Network Settings"), pageRouting, true);
    connect(btnNetSettings, &QToolButton::clicked, ui->menu_routing_settings, &QAction::trigger);

    routeHeader->addWidget(routeTitle);
    routeHeader->addStretch(1);
    routeHeader->addWidget(btnRuleTest);
    routeHeader->addWidget(btnUpdateRules);
    routeHeader->addWidget(btnEditRoute);
    routeHeader->addWidget(btnNetSettings);
    routeOuter->addLayout(routeHeader);

    auto *routeScroll = new QScrollArea(pageRouting);
    routeScroll->setFrameShape(QFrame::NoFrame);
    routeScroll->setWidgetResizable(true);
    auto *routeCardsHost = new QWidget(routeScroll);
    m_routeCardsLayout = new QGridLayout(routeCardsHost);
    m_routeCardsLayout->setContentsMargins(0, 0, 0, 0);
    m_routeCardsLayout->setSpacing(8);
    routeScroll->setWidget(routeCardsHost);
    routeOuter->addWidget(routeScroll, 1);

    auto *routeQuickRow = new QHBoxLayout();
    routeQuickRow->setSpacing(8);
    auto *adblockCard = makeSwitchRow(tr("Enable ad blocker"), m_adblockSwitch, pageRouting);
    connect(m_adblockSwitch, &QAbstractButton::clicked, this, [this] { ui->actionAdblock->trigger(); });
    auto *warpCard = makeSwitchRow(tr("Enable WARP"), m_warpSwitch, pageRouting);
    connect(m_warpSwitch, &QAbstractButton::clicked, this, [this] { ui->actionWarp->trigger(); });
    routeQuickRow->addWidget(adblockCard, 1);
    routeQuickRow->addWidget(warpCard, 1);
    routeOuter->addLayout(routeQuickRow);

    m_navStack->addWidget(pageRouting);

    // === PAGE 5: TOOLS ===
    auto *pageTools = new QWidget(m_navStack);
    auto *toolsLay = new QVBoxLayout(pageTools);
    toolsLay->setContentsMargins(14, 12, 14, 12);
    toolsLay->setSpacing(10);

    auto *toolsTitle = new QLabel(tr("Tools"), pageTools);
    toolsTitle->setFont(secFont);
    toolsLay->addWidget(toolsTitle);

    auto *toolsGrid = new QGridLayout();
    toolsGrid->setSpacing(10);
    struct ToolDef { QString title; QString desc; QAction *action; };
    const QList<ToolDef> toolDefs = {
        {tr("Speed test current connection"), tr("Measure throughput through the active tunnel (F6)"), ui->actionSpeedtest_Current},
        {tr("Open web dashboard"), tr("Launch external core web dashboard"), ui->menu_open_dashboard},
        {tr("OTP Manager"), tr("Manage two-factor authentication codes"), ui->menu_otp_manager},
        {tr("Traffic Statistics"), tr("View historical traffic breakdown by profile"), ui->actionTraffic_Stats},
        {tr("Auto Selector Stats"), tr("Inspect automatic node selector status"), ui->actionAuto_Selector},
        {tr("Open config folder"), tr("Reveal configuration files and database directory"), ui->menu_open_config_folder},
    };
    for (int i = 0; i < toolDefs.size(); ++i) {
        auto *card = makeActionCard(toolDefs[i].title, toolDefs[i].desc, pageTools);
        QAction *act = toolDefs[i].action;
        connect(card, &QPushButton::clicked, act, &QAction::trigger);
        toolsGrid->addWidget(card, i / 2, i % 2);
    }
    toolsLay->addLayout(toolsGrid);
    toolsLay->addStretch(1);
    m_navStack->addWidget(pageTools);

    // === PAGE 6: SETTINGS ===
    auto *pageSettings = new QWidget(m_navStack);
    auto *setLay = new QVBoxLayout(pageSettings);
    setLay->setContentsMargins(14, 12, 14, 12);
    setLay->setSpacing(10);

    auto *setTitle = new QLabel(tr("Settings & System"), pageSettings);
    setTitle->setFont(secFont);
    setLay->addWidget(setTitle);

    // Quick system switches
    auto *sysRow = new QHBoxLayout();
    sysRow->setSpacing(8);
    auto *autorunCard = makeSwitchRow(tr("Start with system"), m_autorunSwitch, pageSettings);
    connect(m_autorunSwitch, &QAbstractButton::clicked, this, [this] { ui->actionStart_with_system->trigger(); });
    auto *rememberCard = makeSwitchRow(tr("Remember last profile"), m_rememberSwitch, pageSettings);
    connect(m_rememberSwitch, &QAbstractButton::clicked, this, [this] { ui->actionRemember_last_proxy->trigger(); });
    auto *lanCard = makeSwitchRow(tr("Allow LAN"), m_allowLanSwitch, pageSettings);
    connect(m_allowLanSwitch, &QAbstractButton::clicked, this, [this] { ui->actionAllow_LAN->trigger(); });
    sysRow->addWidget(autorunCard, 1);
    sysRow->addWidget(rememberCard, 1);
    sysRow->addWidget(lanCard, 1);
    setLay->addLayout(sysRow);

    // Quick theme switcher
    auto *themeCard = new QFrame(pageSettings);
    themeCard->setProperty("modernCard", true);
    auto *themeLay = new QHBoxLayout(themeCard);
    themeLay->setContentsMargins(12, 8, 12, 8);
    themeLay->setSpacing(8);
    themeLay->addWidget(new QLabel(tr("Theme"), themeCard));
    themeLay->addStretch(1);
    const QList<QPair<QString, QString>> themeOptions = {
        {QStringLiteral("ModernDark"),  tr("Dark")},
        {QStringLiteral("ModernLight"), tr("Light")},
        {QStringLiteral("System"),      tr("System")},
    };
    for (const auto &[themeName, themeLabel] : themeOptions) {
        auto *tBtn = makeToolbarPill(themeLabel, themeCard);
        connect(tBtn, &QToolButton::clicked, this, [themeName] {
            themeManager()->ApplyTheme(themeName);
            Engine::SettingsService::Update([themeName](Configs::SettingsValues &v) { v.theme = themeName; });
        });
        themeLay->addWidget(tBtn);
    }
    setLay->addWidget(themeCard);

    // Dialog launcher cards
    auto *setGrid = new QGridLayout();
    setGrid->setSpacing(10);
    const QList<ToolDef> setDefs = {
        {tr("Basic Settings"), tr("Theme, language, ports, core, shortcuts"), ui->menu_basic_settings},
        {tr("Tun Settings"), tr("TUN stack, MTU, DNS, process exclusions"), ui->menu_vpn_settings},
        {tr("Network Settings"), tr("Routing rules, DNS, WARP, adblock"), ui->menu_routing_settings},
        {tr("Preset Settings"), tr("Default templates and testing endpoints"), ui->menu_preset_settings},
        {tr("Integration Settings"), tr("Remote API, deep links, external tools"), ui->menu_integration_settings},
        {tr("Check for updates"), tr("Verify latest release version"), ui->actionCheck_For_Update},
        {tr("About"), tr("Version info and licenses"), ui->actionAbout},
    };
    for (int i = 0; i < setDefs.size(); ++i) {
        auto *card = makeActionCard(setDefs[i].title, setDefs[i].desc, pageSettings);
        QAction *act = setDefs[i].action;
        connect(card, &QPushButton::clicked, act, &QAction::trigger);
        setGrid->addWidget(card, i / 2, i % 2);
    }
    setLay->addLayout(setGrid);
    setLay->addStretch(1);
    m_navStack->addWidget(pageSettings);

    mainLay->addWidget(m_navStack, 1);
    rootLayout->addWidget(mainCol, 1);

    setCentralWidget(modernRoot);
    setMinimumSize(880, 600);

    connect(m_navGroup, &QButtonGroup::idClicked, this, &MainWindow::switchModernPage);

    // Refresh icons when theme changes
    connect(themeManager(), &ThemeManager::themeChanged, this, [navProfiles, navConnections, navTraffic, navLogs, navRouting, navTools, navSettings] {
        navProfiles->setIcon(ThemedIcon(QStringLiteral("folders")));
        navConnections->setIcon(ThemedIcon(QStringLiteral("arrow-left-right")));
        navTraffic->setIcon(ThemedIcon(QStringLiteral("sliders-horizontal")));
        navLogs->setIcon(ThemedIcon(QStringLiteral("menu")));
        navRouting->setIcon(ThemedIcon(QStringLiteral("route")));
        navTools->setIcon(ThemedIcon(QStringLiteral("wrench")));
        navSettings->setIcon(ThemedIcon(QStringLiteral("settings")));
    });

    refreshModernRoutingPage();
    refreshModernUi();
}

void MainWindow::switchModernPage(int index) {
    if (!m_navStack || index < 0 || index >= m_navStack->count()) return;
    m_navStack->setCurrentIndex(index);
    if (m_navGroup) {
        if (auto *btn = m_navGroup->button(index)) {
            const QSignalBlocker blocker(m_navGroup);
            btn->setChecked(true);
        }
    }
    if (index == 4) refreshModernRoutingPage();
    if (index == 0) refresh_proxy_list_column_size();
    syncConnectionViewState();
}

void MainWindow::refreshModernRoutingPage() {
    if (!m_routeCardsLayout) return;
    while (QLayoutItem *item = m_routeCardsLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) w->deleteLater();
        delete item;
    }
    const auto routes = Configs::dataManager->routesRepo->GetAllRouteProfiles();
    const int activeId = Configs::ActiveRouteId();
    for (int i = 0; i < routes.size(); ++i) {
        const auto &route = routes[i];
        const bool isActive = route->id == activeId;
        auto *card = makeActionCard(route->name, isActive ? tr("Active routing profile") : tr("Click to activate"), m_routeCardsLayout->parentWidget());
        card->setProperty("activeRoute", isActive);
        repolish(card);
        const int rid = route->id;
        connect(card, &QPushButton::clicked, this, [this, rid] {
            connection()->chooseRoute(rid);
        });
        m_routeCardsLayout->addWidget(card, i / 3, i % 3);
    }
}

void MainWindow::refreshModernUi() {
    const auto *settings = Configs::dataManager->settingsRepo.get();
    if (!settings) return;

    auto syncSwitch = [](ToggleSwitch *sw, bool val) {
        if (!sw) return;
        const QSignalBlocker blocker(sw);
        sw->setChecked(val);
    };

    syncSwitch(m_tunSwitch, settings->spmode_vpn);
    syncSwitch(m_sysProxySwitch, settings->spmode_system_proxy);
    syncSwitch(m_adblockSwitch, settings->adblock_enable);
    syncSwitch(m_warpSwitch, Configs::ExitOf(settings->exit_through) == Configs::ExitThrough::Warp);
    syncSwitch(m_autorunSwitch, ui->actionStart_with_system->isChecked());
    syncSwitch(m_rememberSwitch, settings->remember_enable);
    syncSwitch(m_allowLanSwitch, QStringList{"::", "0.0.0.0"}.contains(settings->inbound_address));

    if (m_connectBtn) {
        const auto running = runningSnapshot();
        const auto connState = connection()->connectionState();
        const bool connecting = connState == ConnectionState::Connecting;
        const bool disconnecting = connState == ConnectionState::Stopping;
        const bool stopHeld = connecting && connection()->stopPending();

        QString stateProp = QStringLiteral("idle");
        QString label;
        if (connecting && !stopHeld) {
            stateProp = QStringLiteral("busy");
            label = QStringLiteral("⏻  ") + tr("Connecting");
        } else if (connecting || disconnecting) {
            stateProp = QStringLiteral("busy");
            label = QStringLiteral("⏻  ") + tr("Disconnecting");
        } else if (running != nullptr) {
            stateProp = QStringLiteral("running");
            label = QStringLiteral("⏻  ") + tr("Disconnect");
        } else {
            label = QStringLiteral("⏻  ") + tr("Connect");
        }
        m_connectBtn->setText(label);
        m_connectBtn->setEnabled(connecting || disconnecting || running != nullptr || get_profile_to_start() >= 0);
        if (m_connectBtn->property("connState").toString() != stateProp) {
            m_connectBtn->setProperty("connState", stateProp);
            repolish(m_connectBtn);
        }
    }

    if (m_routePillBtn) {
        const QString routeName = Configs::dataManager->routesRepo->GetRouteProfileName(Configs::ActiveRouteId()).value_or(tr("Default"));
        m_routePillBtn->setText(tr("Routing") + QStringLiteral(": ") + routeName);
    }

    if (m_exitIpBtn) {
        const auto running = runningSnapshot();
        if (!running) {
            m_exitIpBtn->setText(tr("Exit IP: —"));
            m_exitIpBtn->setToolTip(tr("Start a profile to inspect exit IP and geo-location"));
        } else {
            const QString ip = !running->runningExitIp.isEmpty() ? running->runningExitIp : running->ip_out;
            QString geo = running->runningCountryInfo;
            if (geo.isEmpty() && !running->test_country.isEmpty()) {
                const QString flag = CountryCodeToFlag(running->test_country);
                geo = flag.isEmpty() ? running->test_country : (flag + QLatin1Char(' ') + running->test_country);
            }

            if (m_exitLookupInFlight) {
                m_exitIpBtn->setText(tr("Detecting exit IP..."));
            } else if (!geo.isEmpty() && !ip.isEmpty()) {
                m_exitIpBtn->setText(QStringLiteral("%1 · %2").arg(geo, ip));
            } else if (!geo.isEmpty()) {
                m_exitIpBtn->setText(geo);
            } else if (!ip.isEmpty()) {
                m_exitIpBtn->setText(QStringLiteral("🌐 %1").arg(ip));
            } else {
                m_exitIpBtn->setText(tr("Detect exit IP"));
            }
            m_exitIpBtn->setToolTip(ip.isEmpty() ? tr("Click to detect exit IP and geo-location")
                                                 : tr("Exit IP: %1 (click to copy)").arg(ip));
        }
    }

    if (m_navStack && m_navStack->currentIndex() == 4) {
        refreshModernRoutingPage();
    }
}

void MainWindow::triggerActiveExitIpLookup() {
    const auto running = runningSnapshot();
    if (!running) {
        ui->actionResolve_Selected_Out_IP->trigger();
        return;
    }
    if (m_exitLookupInFlight) return;
    m_exitLookupInFlight = true;
    if (m_exitIpRefreshBtn) m_exitIpRefreshBtn->setEnabled(false);
    refreshModernUi();

    const QString provider = Configs::dataManager->settingsRepo->exit_lookup_provider;
    QPointer<MainWindow> guard(this);
    runOnNewThread([guard, running, provider] {
        QString error;
        const auto info = Configs_network::LookupExit(provider, &error);
        const QString text = info.hasCountry() ? Configs_network::ExitLocationText(info) : QString();
        const QString ip = info.ip;
        runOnUiThread([guard, running, text, ip, error] {
            if (!guard) return;
            guard->m_exitLookupInFlight = false;
            if (guard->m_exitIpRefreshBtn) guard->m_exitIpRefreshBtn->setEnabled(true);
            if (guard->runningSnapshot() == running) {
                if (!text.isEmpty()) running->runningCountryInfo = text;
                if (!ip.isEmpty()) running->runningExitIp = ip;
                guard->refresh_status();
            } else {
                guard->refreshModernUi();
            }
            if (text.isEmpty() && ip.isEmpty() && !error.isEmpty()) {
                QToolTip::showText(QCursor::pos(), MainWindow::tr("Exit IP lookup failed: %1").arg(error));
            }
        });
    });
}
