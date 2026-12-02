#include "RepositoryPublisher.h"

#include "Logger.h"
#include "ProcessRunner.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace umami {

namespace {

std::string Trim(const std::string& value) {
	std::size_t start = 0;
	while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])))
		++start;
	std::size_t end = value.size();
	while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])))
		--end;
	return value.substr(start, end - start);
}
//---------------------------------------------------------------------------------------------------------------------------------//

std::string Unquote(const std::string& value) {
	if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
		return value.substr(1, value.size() - 2);
	return value;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool WriteAtomically(const std::filesystem::path& path, const std::string& contents, std::string& error) {
	std::filesystem::path temporaryPath = path;
	temporaryPath += ".new";
	{
		std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
		if (!output) {
			error = "could not open '" + temporaryPath.string() + "' for writing";
			return false;
		}
		output << contents;
		if (!output.good()) {
			error = "could not write '" + temporaryPath.string() + "'";
			return false;
		}
	}
	std::error_code status;
	std::filesystem::rename(temporaryPath, path, status);
	if (status) {
		std::filesystem::remove(temporaryPath);
		error = "could not replace '" + path.string() + "': " + status.message();
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool ValidateRepositoryInfo(const RepositoryInfo& info, std::string& error) {
	if (info.name.empty() || info.vendor.empty() || info.summary.empty() || info.baseUrl.empty()
		|| info.identifier.empty() || info.architecture.empty()) {
		error = "repo.info must contain name, vendor, summary, baseurl, identifier and architecture";
		return false;
	}
	if (info.baseUrl.rfind("https://", 0) != 0) {
		error = "repository baseurl must use HTTPS";
		return false;
	}
	if (info.architecture.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")
		!= std::string::npos) {
		error = "repository architecture contains unsupported characters";
		return false;
	}
	if (info.priority > 255) {
		error = "repository priority must be between 0 and 255";
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool PackageMatchesRepository(const std::filesystem::path& packageFile, const RepositoryInfo& info,
	const PackageDetails& details, std::string& error) {
	if (!std::equal(details.vendor.begin(), details.vendor.end(), info.vendor.begin(), info.vendor.end(),
		[](unsigned char first, unsigned char second) { return std::tolower(first) == std::tolower(second); })) {
		error = "package '" + packageFile.filename().string() + "' has vendor '"
			+ details.vendor + "'; this repository requires vendor '" + info.vendor
			+ "' from repo.info. Rebuild the HPKG with the matching vendor.";
		return false;
	}
	if (details.architecture != info.architecture && details.architecture != "any") {
		error = "package '" + packageFile.filename().string() + "' targets '" + details.architecture
			+ "', not repository architecture '" + info.architecture + "'";
		return false;
	}
	std::string canonicalName = details.name + "-" + details.version + "-" + details.architecture + ".hpkg";
	if (packageFile.filename() != canonicalName) {
		error = "package filename '" + packageFile.filename().string() + "' is not canonical; expected '"
			+ canonicalName + "'";
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool CollectPackages(const std::filesystem::path& directory, std::vector<std::filesystem::path>& packages,
	std::string& error) {
	std::filesystem::path packageDirectory = directory / "packages";
	std::error_code status;
	if (!std::filesystem::is_directory(packageDirectory, status) || status) {
		error = "package directory not found at '" + packageDirectory.string() + "'";
		return false;
	}
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(packageDirectory, status)) {
		if (status) {
			error = "could not read package directory: " + status.message();
			return false;
		}
		if (entry.is_regular_file() && entry.path().extension() == ".hpkg")
			packages.push_back(entry.path());
	}
	std::sort(packages.begin(), packages.end());
	if (packages.empty()) {
		error = "repository contains no .hpkg files";
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool InspectRepositoryPackages(const std::vector<std::filesystem::path>& packages, const RepositoryInfo& info,
	const ProcessRunner& runner, const Logger& logger, std::string& error) {
	for (const std::filesystem::path& packageFile : packages) {
		PackageDetails details;
		if (!InspectPackage(packageFile, runner, logger, details, error))
			return false;
		if (!PackageMatchesRepository(packageFile, info, details, error))
			return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool ValidateRepositoryIndex(const std::filesystem::path& directory, const ProcessRunner& runner,
	const Logger& logger, std::string& error) {
	std::vector<std::string> arguments = {"package_repo", "list", "-f", (directory / "repo").string()};
	std::string output;
	return RunPackageCommand(arguments, runner, logger, output, error);
}
//---------------------------------------------------------------------------------------------------------------------------------//

}

bool LoadRepositoryInfo(const std::filesystem::path& path, RepositoryInfo& info, std::string& error) {
	info = RepositoryInfo();
	error.clear();
	std::ifstream input(path);
	if (!input) {
		error = "could not open repository information '" + path.string() + "'";
		return false;
	}
	std::string line;
	while (std::getline(input, line)) {
		line = Trim(line);
		if (line.empty() || line.front() == '#')
			continue;
		std::size_t separator = line.find_first_of(" \t");
		if (separator == std::string::npos) {
			error = "invalid repo.info line: " + line;
			return false;
		}
		std::string key = line.substr(0, separator);
		std::string value = Unquote(Trim(line.substr(separator + 1)));
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char character) {
			return static_cast<char>(std::tolower(character));
		});
		if (key == "name")
			info.name = value;
		else if (key == "vendor")
			info.vendor = value;
		else if (key == "summary")
			info.summary = value;
		else if (key == "baseurl")
			info.baseUrl = value;
		else if (key == "identifier")
			info.identifier = value;
		else if (key == "architecture")
			info.architecture = value;
		else if (key == "priority") {
			try {
				std::size_t parsed = 0;
				unsigned long priority = std::stoul(value, &parsed);
				if (parsed != value.size() || priority > 255)
					throw std::out_of_range("priority");
				info.priority = static_cast<unsigned int>(priority);
			} catch (...) {
				error = "repo.info priority must be between 0 and 255";
				return false;
			}
		}
	}
	return ValidateRepositoryInfo(info, error);
}
//---------------------------------------------------------------------------------------------------------------------------------//

#if 0 // Standalone repository initialisation
bool InitialiseRepository(const std::filesystem::path& directory, const std::string& baseUrl,
	const std::string& identifier, const std::string& architecture, std::string& error) {
	RepositoryInfo info;
	info.name = "Umami";
	info.vendor = "Sikosis";
	info.summary = "Applications published through Umami";
	info.baseUrl = baseUrl;
	info.identifier = identifier;
	info.architecture = architecture;
	if (!ValidateRepositoryInfo(info, error))
		return false;
	std::error_code status;
	std::filesystem::create_directories(directory / "packages", status);
	if (status) {
		error = "could not create repository directory: " + status.message();
		return false;
	}
	std::filesystem::path infoPath = directory / "repo.info";
	if (std::filesystem::exists(infoPath, status)) {
		error = "repository information already exists at '" + infoPath.string() + "'";
		return false;
	}
	std::ostringstream contents;
	contents << "name " << info.name << '\n'
		<< "vendor \"" << info.vendor << "\"\n"
		<< "summary \"" << info.summary << "\"\n"
		<< "priority " << info.priority << '\n'
		<< "baseurl " << info.baseUrl << '\n'
		<< "identifier " << info.identifier << '\n'
		<< "architecture " << info.architecture << '\n';
	return WriteAtomically(infoPath, contents.str(), error);
}
//---------------------------------------------------------------------------------------------------------------------------------//

#endif

bool AddRepositoryPackage(const std::filesystem::path& directory, const std::filesystem::path& packageFile,
	const ProcessRunner& runner, const Logger& logger, PackageDetails& details, std::string& error) {
	RepositoryInfo info;
	if (!LoadRepositoryInfo(directory / "repo.info", info, error))
		return false;
	if (!InspectPackage(packageFile, runner, logger, details, error))
		return false;
	if (!PackageMatchesRepository(packageFile, info, details, error))
		return false;
	std::filesystem::path destination = directory / "packages" / packageFile.filename();
	std::error_code status;
	if (std::filesystem::exists(destination, status)) {
		error = details.name + " " + details.version + " (" + details.architecture
			+ ") is already in the repository. To publish a new build, bump the package version or revision and try again.";
		return false;
	}
	std::filesystem::path temporaryPath = destination;
	temporaryPath += ".new";
	std::filesystem::copy_file(packageFile, temporaryPath, std::filesystem::copy_options::none, status);
	if (status) {
		error = "could not copy package: " + status.message();
		return false;
	}
	std::filesystem::rename(temporaryPath, destination, status);
	if (status) {
		std::filesystem::remove(temporaryPath);
		error = "could not publish package into repository: " + status.message();
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool RemoveRepositoryPackage(const std::filesystem::path& directory, const std::string& packageFilename,
	std::string& error) {
	std::filesystem::path filename(packageFilename);
	if (filename.filename() != filename || filename.extension() != ".hpkg") {
		error = "package removal requires one .hpkg filename without a directory";
		return false;
	}
	std::filesystem::path packagePath = directory / "packages" / filename;
	std::error_code status;
	if (!std::filesystem::is_regular_file(packagePath, status) || status) {
		error = "package not found at '" + packagePath.string() + "'";
		return false;
	}
	if (!std::filesystem::remove(packagePath, status) || status) {
		error = "could not remove package '" + packagePath.string() + "': " + status.message();
		return false;
	}
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool BuildRepository(const std::filesystem::path& directory, const ProcessRunner& runner,
	const Logger& logger, RepositoryBuildSummary& summary, std::string& error) {
	RepositoryInfo info;
	if (!LoadRepositoryInfo(directory / "repo.info", info, error))
		return false;
	std::vector<std::filesystem::path> packages;
	if (!CollectPackages(directory, packages, error)
		|| !InspectRepositoryPackages(packages, info, runner, logger, error))
		return false;
	std::filesystem::path stagingDirectory = directory / ".umami-build";
	std::error_code status;
	std::filesystem::remove_all(stagingDirectory, status);
	if (status) {
		error = "could not clear repository build directory: " + status.message();
		return false;
	}
	std::filesystem::create_directories(stagingDirectory, status);
	if (status) {
		error = "could not create repository build directory: " + status.message();
		return false;
	}
	std::filesystem::copy_file(directory / "repo.info", stagingDirectory / "repo.info",
		std::filesystem::copy_options::none, status);
	if (status) {
		error = "could not stage repo.info: " + status.message();
		return false;
	}
	std::vector<std::string> arguments = {"package_repo", "create", (stagingDirectory / "repo.info").string()};
	for (const std::filesystem::path& packageFile : packages)
		arguments.push_back(packageFile.string());
	std::string output;
	if (!RunPackageCommand(arguments, runner, logger, output, error))
		return false;
	if (!ComputeSha256(stagingDirectory / "repo", runner, logger, summary.checksum, error))
		return false;
	if (!ValidateRepositoryIndex(stagingDirectory, runner, logger, error))
		return false;
	std::filesystem::path stagedIndex = directory / "repo.new";
	std::filesystem::rename(stagingDirectory / "repo", stagedIndex, status);
	if (status) {
		error = "could not stage repository index: " + status.message();
		return false;
	}
	std::filesystem::rename(stagedIndex, directory / "repo", status);
	if (status) {
		std::filesystem::remove(stagedIndex);
		error = "could not replace repository index: " + status.message();
		return false;
	}
	if (!WriteAtomically(directory / "repo.sha256", summary.checksum + "\n", error))
		return false;
	std::filesystem::remove_all(stagingDirectory, status);
	summary.packageCount = packages.size();
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool CheckRepository(const std::filesystem::path& directory, const ProcessRunner& runner,
	const Logger& logger, RepositoryBuildSummary& summary, std::string& error) {
	RepositoryInfo info;
	if (!LoadRepositoryInfo(directory / "repo.info", info, error))
		return false;
	std::vector<std::filesystem::path> packages;
	if (!CollectPackages(directory, packages, error)
		|| !InspectRepositoryPackages(packages, info, runner, logger, error))
		return false;
	if (!std::filesystem::is_regular_file(directory / "repo")
		|| !std::filesystem::is_regular_file(directory / "repo.sha256")) {
		error = "repository index is incomplete; run 'umami repo build " + directory.string() + "'";
		return false;
	}
	std::ifstream checksumFile(directory / "repo.sha256");
	std::string expectedChecksum;
	checksumFile >> expectedChecksum;
	if (!ComputeSha256(directory / "repo", runner, logger, summary.checksum, error))
		return false;
	if (expectedChecksum != summary.checksum) {
		error = "repo.sha256 does not match the repository index";
		return false;
	}
	if (!ValidateRepositoryIndex(directory, runner, logger, error))
		return false;
	summary.packageCount = packages.size();
	return true;
}
//---------------------------------------------------------------------------------------------------------------------------------//

}
