#pragma once

#include <functional>

class QWidget;

// The image converter sub-page. goHome is called by the page's top-left
// button and must bring navigation back to Home.
QWidget *createImageConverterPage(std::function<void()> goHome);
