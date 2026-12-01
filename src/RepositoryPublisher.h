#ifndef UMAMI_REPOSITORY_PUBLISHER_H
#define UMAMI_REPOSITORY_PUBLISHER_H

#include "PackageManager.h"

#include <cstddef>
#include <filesystem>
#include <string>

namespace umami {

class Logger;
class ProcessRunner;

struct RepositoryInfo {
	std::string name;
	std::string vendor;
	std::string summary;
	unsigned int priority = 1;
	std::string baseUrl;
	std::string identifier;
	std::string architecture;
};

struct RepositoryBuildSummary {
	std::size_t packageCount = 0;
	std::string checksum;
};

bool LoadRepositoryInfo(const std::filesystem::path& path, RepositoryInfo& info, std::string& error);
#if 0 // Standalone repository initialisation
bool InitialiseRepository(const std::filesystem::path& directory, const std::string& baseUrl,
	const std::string& identifier, const std::string& architecture, std::string& error);
#endif
bool AddRepositoryPackage(const std::filesystem::path& directory, const std::filesystem::path& packageFile,
	const ProcessRunner& runner, const Logger& logger, PackageDetails& details, std::string& error);
bool RemoveRepositoryPackage(const std::filesystem::path& directory, const std::string& packageFilename,
	std::string& error);
bool BuildRepository(const std::filesystem::path& directory, const ProcessRunner& runner,
	const Logger& logger, RepositoryBuildSummary& summary, std::string& error);
bool CheckRepository(const std::filesystem::path& directory, const ProcessRunner& runner,
	const Logger& logger, RepositoryBuildSummary& summary, std::string& error);

}

#endif
