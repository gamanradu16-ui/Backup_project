#include <iostream>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <cstring>
#include <chrono>
#include "backup_engine.h"

using namespace std;



bool is_destination_outside_source(const filesystem::path &source_path, const filesystem::path &destination_path)
{


	auto current = destination_path;

	while (true) {
			if (filesystem::exists(current) && filesystem::equivalent(current, source_path))
				return false;
			if (current == current.parent_path())
				break;
		current = current.parent_path();
	}
	return true;
}
int main(int argc , char **argv)
{
	std::tm time_of_run;
	bool dry_run = false, is_mirror_search = false,force = false;
	if (argc < 3) {
		cout << "Usage:teddy <source> <dest> [--dry-run] [--mirror] [--force]" << endl;
		return 1;
	}
	std::string source(argv[1]);
	std::string destination(argv[2]);
	for (size_t i = 3; i < argc;i++)
	{
		if (strcmp(argv[i], "--dry-run") == 0)
		{
			if (!dry_run)
				dry_run = true;
			else
			{
				cerr << "Dry run instrunction inserted multiple times \n";
				return 1;
			}


		}
		else if (strcmp(argv[i], "--mirror") == 0)
		{
			if (!is_mirror_search)
				is_mirror_search = true;
			else {
				cerr << "Mirror search instruction inserted multiple times\n";
				return 1;
			}
		}
		else if (strcmp(argv[i], "--force") == 0)
		{
			if (!force)
				force = true;
			else {
				cerr << "Force instruction inserted multiple times\n";
				return 1;
			}
		}
		else {
			cerr << "Unknown instruction inserted \n";
			return 1;
		}
	} 
	auto time_now = chrono::system_clock::now();

	auto num_of_seconds = chrono::system_clock::to_time_t(time_now);

	auto err = localtime_s(&time_of_run, &num_of_seconds);

	if (err)
	{
		cerr << "Error in getting the time of the run \n";
		return 1;
	}

	try {
		if (!filesystem::is_directory(source)) {
			cerr << "Invalid directory\n";
			return 1;
		}
		auto source_path = filesystem::canonical(source);
		auto destination_path = filesystem::weakly_canonical(filesystem::absolute(destination));

		if (!is_destination_outside_source(source_path, destination_path))
		{
			cerr << "Destination needs to be outside the source path" << endl;
			return 1;
		}

		if (is_mirror_search && !filesystem::exists(destination_path))
		{	
			is_mirror_search = false;
		}

		if (filesystem::exists(destination_path) && !filesystem::is_directory(destination_path))
		{
			cerr << "Error destination is not a directory " << endl;
			return 1;
		}

		if (!dry_run) {
			if (!filesystem::exists(destination_path))
			{
				filesystem::create_directories(destination_path);
				cout << "Destination created \n";
			}
		}
		std::vector<SourceAndDest> vec = files_to_be_changed(source_path, destination_path,is_mirror_search,time_of_run);
		if (!dry_run) {
			if (is_mirror_search && !vec.empty() && !force) {
				auto maybe_warning = vec.back();
				if (maybe_warning.state == State::WARNING) {
					cout << "Warning: Large changes detected in the mirror search." << endl;
					cout << "Over "<< MAX_PERCENT_SIZE_CHANGE << " percent of the total size or " << MAX_PERCENT_FILE_CHANGE << " percent of files in the destination directory have been modified." << endl;
					cout << "Program will not proceed with the mirror search to avoid accidental data loss." << endl;
					cout << "To avoid this restricion, use the --force flag" << endl;
					return 1;
				}

			}
			if(!vec.empty() && vec.back().state == State::WARNING)
				vec.pop_back();

			SummaryWritingFiles summary = copy_files(vec);

			cout << "Summary : " << endl;
			cout << summary.total_changes << " ---> Total changes " << endl;
			cout << summary.success_update << " ---> Successful updates " << endl;
			cout << summary.new_directory << " ---> New directories" << endl;
			cout << summary.copies << " ---> Copies made" << endl;
			cout << summary.failed_files << " ---> Failed files " << endl;
			cout << summary.moved_to_deleted << " ---> Files moved to deleted " << endl;

			if (summary.moved_to_deleted) {

				for (auto v : vec)
					if (v.state == State::DELETED_DIRECTORY && v.success)
						cout << "Moved directory from location " << v.dest.string() << " to location " << v.source.string() << endl;
					else if(v.state == State::DELETED_FILE && v.success)
						cout << "Moved file from location " << v.dest.string() << " to location " << v.source.string() << endl;
			}

			if (summary.paths_of_failure.size() > 0)
				cout << "Failed files :" << endl;

			for (auto& s : summary.paths_of_failure)
				cout << "Source " << s.source_and_dest.first.string() << " --- " << "Destination " << s.source_and_dest.second.string() << "  With error --" << s.error_messages << endl;
			cout << "\n\n";
			if (summary.failed_files)
				return 1;
		
		}
		else
		{


			if (is_mirror_search && !vec.empty()) {
				auto maybe_warning = vec.back();
				if (maybe_warning.state == State::WARNING) {
					cout << "Warning: Large changes detected in the mirror search." << endl;
					cout << "Over " << MAX_PERCENT_SIZE_CHANGE << " percent of the total size or " << MAX_PERCENT_FILE_CHANGE << " percent of files in the destination directory have been modified." << endl;
					cout << "Program will not proceed with the mirror search to avoid accidental data loss." << endl;
					cout << "To avoid this restricion, use the --force flag" << endl;
				}

			}

			if (!vec.empty() && vec.back().state == State::WARNING)
				vec.pop_back();

			cout << "Total number of changes = " << vec.size() << endl;

			uintmax_t updates = 0, failed_reads = 0, new_files = 0, new_directory = 0,deleted_directories= 0, deleted_files = 0;
			for (auto& atom : vec) {
				if (atom.state == State::NEEDS_UPDATE)
					updates++;
				else if (atom.state == State::NEW_FILE)
					new_files++;
				else if (atom.state == State::FAILED_READ)
					failed_reads++;
				else if (atom.state == State::NEW_DIRECTORY)
					new_directory++;
				else if (atom.state == State::DELETED_DIRECTORY)
					deleted_directories++;
				else if (atom.state == State::DELETED_FILE)
					deleted_files++;
			}
			cout << "Number of updates ---> " << updates << endl;
			cout << "Number of new files ---> " << new_files << endl;
			cout << "New directory --->" << new_directory << endl;
			cout << "Failed reads ---> " << failed_reads << endl;
			cout << "Deleted directories ---> " << deleted_directories << endl;
			cout << "Deleted files ---> " << deleted_files << endl;
			
			if (failed_reads)
			{
				cout << "See paths of failed reads and errors" << endl;

				for (const auto& atom : vec)
					if (atom.state == State::FAILED_READ)
						cout << "Source : " << atom.source.string() << " --> Destination : " << atom.dest.string() << " Error " << atom.error << endl;

			}

			if (deleted_directories || deleted_files)
			{
				cout << "See paths of deleted files and directories" << endl;
				for (const auto& atom : vec)
					if (atom.state == State::DELETED_DIRECTORY || atom.state == State::DELETED_FILE)
						cout << "Would move : " << atom.dest.string() << " --> " << atom.source.string() << endl;
			}

			if (failed_reads)
				return 1;

		}
	}
	catch (const filesystem::filesystem_error& e)
	{
		cerr << e.what() << endl;
		return 1;
	}
	catch (const runtime_error& e) {
		cerr << e.what() << endl;
		return 1;

	}
}


