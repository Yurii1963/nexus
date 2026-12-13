#pragma once
#include <memory>
#include "core/plugin_system/ModuleManager.h"
namespace nexus { std::unique_ptr<IModule> createTransformsModule(); }
