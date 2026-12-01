#include "PantryPublisher.h"

#include "Logger.h"
#include "PackageManager.h"
#include "RepositoryPublisher.h"

#include <cstdlib>
#include <iostream>
#include <system_error>

namespace umami {

namespace {

constexpr const char* kPantryGitUrl = "https://github.com/sikosis/umami-pantry.git";
constexpr const char* kPantryRepository = "repository/x86_64/current";

struct TemporaryCheckout {
	std::filesystem::path directory;

	~TemporaryCheckout() {
		if (!directory.empty()) {
			std::error_code status;
			std::filesystem::remove_all(directory, status);
		}
	}
	//---------------------------------------------------------------------------------------------------------------------------------//
};

bool ClonePantry(TemporaryCheckout& checkout, const ProcessRunner& runner, const Logger& logger,
	std::string& error) {
	std::error_code status;
	const auto temporaryRoot = std::filesystem::temp_directory_path(status);
	if (status) {
		error = "could not locate the temporary directory: " + status.message();
		return false;
	}
	std::string directory = (temporaryRoot / "umami-pantry-XXXXXX").string();
	if (mkdtemp(directory.data()) == nullptr) {
		error = "could not create a temporary Pantry checkout";
		return false;
	}
	checkout.directory = directory;
	std::string output;
	return RunPackageCommand({"git", "clone", "--depth", "1", "--branch", "main", "--single-branch",
		kPantryGitUrl, directory}, runner, logger, output, error);
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool RemovePreviousPackage(const std::filesystem::path& repository, const std::filesystem::path& addedFile,
	const PackageDetails& added, const ProcessRunner& runner, const Logger& logger,
	std::string& previousVersion, std::string& error) {
	std::error_code status;
	std::filesystem::directory_iterator entry(repository / "packages", status);
	if (status) {
		error = "could not read Pantry packages: " + status.message();
		return false;
	}
	std::string previousFilename;
	const std::filesystem::directory_iterator end;
	for (; entry != end; entry.increment(status)) {
		const auto& path = entry->path();
		if (path.filename() == addedFile.filename() || path.extension() != ".hpkg")
			continue;
		PackageDetails existing;
		if (!InspectPackage(path, runner, logger, existing, error))
			return false;
		if (existing.name != added.name)
			continue;
		if (!previousFilename.empty()) {
			error = "Pantry has multiple existing packages named '" + added.name + "'";
			return false;
		}
		previousFilename = path.filename().string();
		previousVersion = existing.version;
	}
	if (status) {
		error = "could not read Pantry packages: " + status.message();
		return false;
	}
	return previousFilename.empty() || RemoveRepositoryPackage(repository, previousFilename, error);
}
//---------------------------------------------------------------------------------------------------------------------------------//

}

int PublishPantryPackage(const std::filesystem::path& packageFile, const ProcessRunner& runner,
	const Logger& logger, const std::function<bool(const std::string&)>& confirm) {
	std::error_code status;
	if (packageFile.extension() != ".hpkg" || !std::filesystem::is_regular_file(packageFile, status)) {
		logger.Error("choose an existing .hpkg file");
		return 2;
	}
	TemporaryCheckout checkout;
	std::string error;
	std::cout << "Fetching Umami Pantry…\n" << std::flush;
	if (!ClonePantry(checkout, runner, logger, error)) {
		logger.Error(error);
		return 4;
	}
	const std::filesystem::path repository = checkout.directory / kPantryRepository;
	PackageDetails details;
	std::string previousVersion;
	RepositoryBuildSummary summary;
	if (!AddRepositoryPackage(repository, packageFile, runner, logger, details, error)
		|| !RemovePreviousPackage(repository, packageFile, details, runner, logger, previousVersion, error)
		|| !BuildRepository(repository, runner, logger, summary, error)
		|| !CheckRepository(repository, runner, logger, summary, error)) {
		logger.Error(error);
		return 4;
	}
	const std::string package = details.name + " " + details.version;
	const std::string change = previousVersion.empty() ? "Add " + package
		: "Replace " + details.name + " " + previousVersion + " with " + package;
	if (!confirm(change + " in Umami Pantry?")) {
		std::cout << "Cancelled\n";
		return 0;
	}
	const std::string directory = checkout.directory.string();
	std::string output;
	if (!RunPackageCommand({"git", "-C", directory, "add", "-A", "--", kPantryRepository},
			runner, logger, output, error)
		|| !RunPackageCommand({"git", "-C", directory, "commit", "-m", change + " in Umami Pantry"},
			runner, logger, output, error)
		|| !RunPackageCommand({"git", "-C", directory, "push", "origin", "main"},
			runner, logger, output, error)) {
		logger.Error(error);
		return 4;
	}
	std::cout << package << " published to Umami Pantry. Refresh HaikuDepot to see it.\n";
	return 0;
}
//---------------------------------------------------------------------------------------------------------------------------------//

}
