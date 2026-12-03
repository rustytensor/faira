// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "appwindow.h"

#include "appearance.h"
#include "browser.h"
#include "tabs.h"
#include "thumbnailer.h"
#include "fileglyphs.h"
#include "iconprovider.h"
#include "themeicons.h"
#include "thumbnailprovider.h"
#include "translations.h"

#include <QIcon>

#include <QQuickWindow>
#include <QVariantMap>

AppWindow::AppWindow(const QString &settingsFile)
    : m_language(Translations::install()),
      m_tabs(std::make_unique<Tabs>(settingsFile)),
      m_thumbnailer(std::make_shared<Faira::Thumbnailer>()),
      m_engine(std::make_unique<QQmlApplicationEngine>())
{
    // The engine owns the provider.
    m_engine->addImageProvider(ThumbnailProvider::id(), new ThumbnailProvider(m_thumbnailer));
    m_engine->addImageProvider(IconProvider::id(), new IconProvider());
    m_engine->addImageProvider(GlyphProvider::id(), new GlyphProvider());
    IconIndex::setPlaces(IconPlaces::now(ThemeIcons::themeInUse()));
}

AppWindow::~AppWindow()
{
    m_engine.reset();
}

Browser &AppWindow::browser() const
{
    return *m_tabs->browser();
}

bool AppWindow::load(const QString &location)
{
    return load(QStringList{ location });
}

bool AppWindow::load(const QStringList &locations)
{
    // The folders are asked for first, so they are being read while the window builds.
    const QStringList each = locations.isEmpty() ? QStringList{ QString() } : locations;
    for (const QString &location : each)
        m_tabs->open(location, true, m_tabs->count());
    m_tabs->activate(0);
    m_engine->setInitialProperties(
            { { QStringLiteral("tabs"), QVariant::fromValue(m_tabs.get()) } });
    m_engine->loadFromModule("Faira", "Main");
    // The graph looks are read by Appearance, which watches their files and the choice; the
    // browsers' Preferences and menus follow what it finds.
    if (auto *appearance = m_engine->singletonInstance<Appearance *>("Faira", "Appearance")) {
        QObject::connect(appearance, &Appearance::changed, m_tabs.get(),
                         [appearance] { Browser::followGraphLooks(appearance->graphLooks()); });
    }
    return window() != nullptr;
}

QQuickWindow *AppWindow::window() const
{
    const auto roots = m_engine->rootObjects();
    return roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(roots.first());
}
