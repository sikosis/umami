#ifndef UMAMI_PANTRY_PUBLISHER_H
#define UMAMI_PANTRY_PUBLISHER_H

#include <filesystem>
#include <functional>
#include <string>

namespace umami {

class Logger;
class ProcessRunner;

inline constexpr char kPantryRepositoryUrl[]
	= "https://raw.githubusercontent.com/sikosis/umami-pantry/main/repository/x86_64/current";

int PublishPantryPackage(const std::filesystem::path& packageFile, const ProcessRunner& runner,
	const Logger& logger, const std::function<bool(const std::string&)>& confirm);

}

#endif
