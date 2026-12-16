#ifndef GRAPH_IO_H
#define GRAPH_IO_H

#include "graph.h"

#include <string>

// Saves the complete editable graph to the native DIGRAPH text format.
bool saveGraphToFile(const GraphApp& graph, const std::string& path,
                     std::string& error);

// Loads native DIGRAPH files, MATRIX imports, or EDGE_LIST imports.
// The current graph is replaced only when the entire file passes validation.
bool loadGraphFromFile(GraphApp& graph, const std::string& path,
                       std::string& error);

#endif
