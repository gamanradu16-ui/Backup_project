#pragma once
#include <filesystem>
#include <vector>
#include <string>
#include <cstdint>
#include <utility>
#include <ctime>

enum State {
	NEW_FILE,
	NEEDS_UPDATE,
	FAILED_READ,
	NEW_DIRECTORY,
	DELETED_FILE,
	DELETED_DIRECTORY	
};
struct SourceAndDest {
	std::filesystem::path source, dest;
	State state;
	bool success;
	std::string error;
};
struct Atom_for_Summary {
	std::pair<std::filesystem::path, std::filesystem::path> source_and_dest;
	std::string error_messages;
};
struct SummaryWritingFiles {
	std::uintmax_t total_changes, failed_files, copies, success_update,new_directory,moved_to_deleted;
	std::vector<Atom_for_Summary> paths_of_failure;
};
bool has_file_been_changed(const std::filesystem::path& source_file, const std::filesystem::path& destination_file);
std::vector<SourceAndDest> files_to_be_changed(const std::filesystem::path& source_path, const std::filesystem::path& destination_path,const bool &is_mirror_search,const std::tm time_of_run_param);
SummaryWritingFiles copy_files(std::vector<SourceAndDest>& vec);