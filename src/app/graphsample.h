// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "graphlook.h"

#include <QByteArray>
#include <QString>

#include <optional>

class Appearance;

// Backs "faira --print-graph-sample <position> [--graph-sample-zoom <factor>]": the graph Faira
// would draw for a fixed sample tree in the current look, as one line of JSON, so its shapes can
// be checked from outside without a window or files on disk.
//
// The tree: a root holding docs/ (notes.txt, plan.md and old/, which holds 2019.txt), music/
// (a.flac, b.flac), an empty photos/ and readme.txt: 11 nodes and 10 edges. It is laid out as
// the graph view lays out a folder and seen in a 1200 by 800 px view from the view's starting
// camera and rotation, its zoom times the factor, with time stopped. Every edge carries one
// pulse, its head at <position> of the edge's path length in 3D from the parent, in the look's
// pulse style and edge shape; a trail's tail is sampled at most 2 px apart.
namespace GraphSample {

inline constexpr double ViewWidth = 1200;
inline constexpr double ViewHeight = 800;
inline constexpr double TailStep = 2;

// The position (a number from 0 to 1) and zoom factor (a number above 0) as given on the command
// line, or nothing for a value that is neither.
std::optional<double> positionFrom(const QString &text);
std::optional<double> zoomFrom(const QString &text);

// The JSON object, compact, for the graph drawn in palette, of the look with this id.
QByteArray json(const Faira::GraphPalette &palette, const QString &look, double position,
                double zoomFactor);
// The same for what appearance holds now.
QByteArray json(const Appearance &appearance, double position, double zoomFactor);

} // namespace GraphSample
