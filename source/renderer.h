#ifndef RENDERER_H
#define RENDERER_H

#include "editor.h"
#include "playback.h"

void initializeRenderer();
void shutdownRenderer();

void drawMouseCursorOverlay();

void drawInterface(const GraphApp& graph, const EditorState& editor,
                   const PlaybackState& playback);

#endif
