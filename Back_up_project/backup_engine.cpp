#include <filesystem>
#include <iostream>
#include <fstream>
#include <cstring>
#include <stdexcept>
#include <cstdint>
#include <vector>
#include "backup_engine.h"
#include <Windows.h>
#include <cwctype>
#include <unordered_set>
#include <system_error>
#include <iomanip>
#include <sstream>
#include <ctime>

bool has_file_been_changed(const std::filesystem::path& source_file,const std::filesystem::path& destination_file)
{
	bool file_size_changed = (std::filesystem::file_size(source_file) != std::filesystem::file_size(destination_file));

	bool modification_time_changed = (std::filesystem::last_write_time(source_file) != std::filesystem::last_write_time(destination_file));

	if (file_size_changed)
		return true;

	if (!file_size_changed && !modification_time_changed) // file size did not chage and they have been modifed at the same time so no check is needed
		return false;


		std::ifstream source(source_file, std::ios::binary);
		if (!source.is_open())
			throw std::runtime_error("Could not open source file ");

		std::ifstream dest(destination_file, std::ios::binary);

		if (!dest.is_open())
			throw std::runtime_error("Could not open destination file");
	
		std::vector<char> buffer_source(64*1024), buffer_destination(64*1024);
		while (true) {
			source.read(buffer_source.data(), buffer_source.size());
			dest.read(buffer_destination.data(), buffer_destination.size());
			std::size_t lenght_read_by_source = source.gcount();
			std::size_t length_read_by_destination = dest.gcount();

			if (source.bad() || dest.bad())
				throw std::runtime_error("Bad read from file");

			if (lenght_read_by_source != length_read_by_destination)
				return true;

			if (lenght_read_by_source == 0 && length_read_by_destination == 0)
				break;

			
			if (memcmp(buffer_source.data(), buffer_destination.data(), lenght_read_by_source) != 0 )
				return true;
		}
	
	return false;

}

std::pair<uintmax_t, uintmax_t> get_size_and_number_of_files(const std::filesystem::path& destination_path) {
	std::uintmax_t total_size = 0;
	std::uintmax_t total_files = 0;
	for ( auto it = std::filesystem::recursive_directory_iterator(destination_path); it != std::filesystem::recursive_directory_iterator(); ++it) {
		const std::filesystem::directory_entry& entry = *it;
		if(it.depth() == 0 && entry.path().filename() == "_deleted")
			it.disable_recursion_pending();
		if (entry.is_regular_file()) {
			total_size += entry.file_size();
			total_files++;
		}
	}
	return { total_size, total_files };
}

std::vector<SourceAndDest> resolve_mirror_search(const std::filesystem::path& destination_path, std::unordered_set<std::wstring> &paths_seen_in_source, const std::tm &time_of_run) {
	std::vector<SourceAndDest> to_be_returned;

	std::filesystem::path deleted_folder_path = destination_path / "_deleted";

	for ( auto it = std::filesystem::recursive_directory_iterator(destination_path); 
		it != std::filesystem::recursive_directory_iterator();
		++it
		) {
		const std::filesystem::directory_entry& destination_entry = *it;
		
		
		if (destination_entry.is_symlink())
		{
			std::cout << "Skipping symbolic links\n";
			continue;
		}
		
		if (destination_entry.path().extension() == ".teddytmp")
		{
			continue;
		}
		
		std::filesystem::path relative_destination_path = destination_entry.path().lexically_relative(destination_path);
		std::wstring relative_destination_path_string = relative_destination_path.wstring();



		for (std::size_t i = 0;i < relative_destination_path_string.size();i++)
			relative_destination_path_string[i] = std::towlower(relative_destination_path_string[i]);



		if (it.depth() == 0 && destination_entry.path().filename() == "_deleted") {
			it.disable_recursion_pending();
			continue;
		}

		

		if (paths_seen_in_source.find(relative_destination_path_string) == paths_seen_in_source.end())
		{
			if (destination_entry.is_directory()) {
				std::ostringstream way_to_get_time;
				way_to_get_time << std::put_time(&time_of_run, "%Y-%m-%d_%H-%M-%S");
				std::string time_to_write_in_folder = way_to_get_time.str();

				std::filesystem::path target_of_deleted = deleted_folder_path / time_to_write_in_folder / relative_destination_path;
				std::pair<std::uintmax_t, std::uintmax_t> size_and_number_of_files = get_size_and_number_of_files(destination_entry.path());
				to_be_returned.push_back(SourceAndDest{ target_of_deleted, destination_entry.path(),State::DELETED_DIRECTORY, false," ", size_and_number_of_files.first, size_and_number_of_files.second});
				it.disable_recursion_pending();
				continue;
			}
			else if (destination_entry.is_regular_file()) {
				std::ostringstream way_to_get_time;
				way_to_get_time << std::put_time(&time_of_run, "%Y-%m-%d_%H-%M-%S");
				std::string time_to_write_in_folder = way_to_get_time.str();

				std::filesystem::path target_of_deleted = deleted_folder_path / time_to_write_in_folder / relative_destination_path;

				to_be_returned.push_back(SourceAndDest{ target_of_deleted, destination_entry.path(),State::DELETED_FILE, false , " ",destination_entry.file_size(), 1});
				continue;
			}
		}
	}
	return to_be_returned;
}

std::vector<SourceAndDest> files_to_be_changed(const std::filesystem::path &source_path, const std::filesystem::path &destination_path , const bool &is_mirror_search,const std::tm time_of_run_param) {

	std::vector<SourceAndDest> to_be_returned_and_resolved_later;
	std::unordered_set<std::wstring> paths_seen_in_source;
	std::tm time_of_run = time_of_run_param;
		for (const auto& entry : std::filesystem::recursive_directory_iterator(source_path)) {
			if (entry.is_symlink())
			{
				std::cout << "Skipping symbolic links\n";
				continue;
			}

			std::filesystem::path relative_source_path = entry.path().lexically_relative(source_path);
			if (is_mirror_search) {
				std::wstring string_path = relative_source_path.wstring();
				for (std::size_t i = 0; i < string_path.size();i++)
					string_path[i] = std::towlower(string_path[i]);
				paths_seen_in_source.insert(string_path);
			}
			std::filesystem::path target_path = destination_path / relative_source_path;

			if (std::filesystem::is_symlink(target_path))
			{
				throw std::runtime_error("Error symbolic link found");
			}

			if (std::filesystem::exists(target_path))
			{
				if ((entry.is_directory() && !std::filesystem::is_directory(target_path)) 
					|| (entry.is_regular_file() && !std::filesystem::is_regular_file(target_path)))
					throw std::runtime_error("Conflict sorurce file type different from destination");
			}

			if (entry.is_directory())
			{
				if (!std::filesystem::exists(target_path))
					to_be_returned_and_resolved_later.push_back(SourceAndDest{ entry.path(),target_path, State::NEW_DIRECTORY, false });
				continue;
			}
			
			if (entry.is_regular_file() && !std::filesystem::exists(target_path)) {
				to_be_returned_and_resolved_later.push_back(SourceAndDest{ entry.path(), target_path, State::NEW_FILE, false });
				continue;
			}
				if (entry.is_regular_file())
				{
					try {
						if (has_file_been_changed(entry.path(), target_path))
							to_be_returned_and_resolved_later.push_back(SourceAndDest{ entry.path(), target_path , State::NEEDS_UPDATE, false });
							
					}
					catch (const std::exception& e) {
						to_be_returned_and_resolved_later.push_back(SourceAndDest{ entry.path(), target_path, State::FAILED_READ, false , e.what()});
					}
					continue;
				}


		
	}
		
		
		if (is_mirror_search) {
			auto vec = resolve_mirror_search(destination_path, paths_seen_in_source, time_of_run);
			to_be_returned_and_resolved_later.insert(to_be_returned_and_resolved_later.end(), vec.begin(), vec.end());

			std::uintmax_t size_of_files = 0, number_of_deleted_files = 0;
			for (auto& elem : vec)
			{
				size_of_files += elem.size_int_bytes;
				number_of_deleted_files += elem.nr_of_files;
			}



			auto number_of_files_and_size = get_size_and_number_of_files(destination_path);

			if ((size_of_files / static_cast<double>(number_of_files_and_size.first)*100 > MAX_PERCENT_SIZE_CHANGE) || (number_of_deleted_files / static_cast<double>(number_of_files_and_size.second) * 100 > MAX_PERCENT_FILE_CHANGE))
				to_be_returned_and_resolved_later.push_back(SourceAndDest{ "", "", State::WARNING, true });
		}
	return to_be_returned_and_resolved_later;

}


void resolve_file(SourceAndDest &element) {
	if (element.state == State::NEEDS_UPDATE)
	{
		auto tmp = element.dest;
		tmp += ".teddytmp";

		std::filesystem::copy_file(element.source,
			tmp,
			std::filesystem::copy_options::overwrite_existing);

		BOOL replaced = ReplaceFileW(
			element.dest.c_str(),
			tmp.c_str(),
			nullptr,
			0,
			nullptr,
			nullptr
		);
		if (!replaced)
		{
			auto error = GetLastError();
			std::error_code ec;
			std::filesystem::remove(tmp, ec);
			throw std::system_error(
				static_cast<int>(error),
				std::system_category(),
				"Could not replace backup file"
			);
		}
		element.success = true;
	}
	else if (element.state == State::NEW_FILE)
	{
		std::filesystem::create_directories(element.dest.parent_path());
		std::filesystem::copy_file(element.source, element.dest);

		element.success = true;
	}
	else if (element.state == State::NEW_DIRECTORY) {
		std::filesystem::create_directories(element.dest);
		element.success = true;
	}
	else if (element.state == State::DELETED_DIRECTORY) {
		std::filesystem::create_directories(element.source.parent_path());
		std::filesystem::rename(element.dest, element.source);

		element.success = true;

	}
	else if (element.state == State::DELETED_FILE)
	{
		std::filesystem::create_directories(element.source.parent_path());
		std::filesystem::rename(element.dest, element.source);
		element.success = true;
	}

}

SummaryWritingFiles copy_files( std::vector<SourceAndDest>& vec)
{
	SummaryWritingFiles summary{ 0,0,0,0,0,0,{} };

	summary.total_changes = vec.size();


	
	
	for (auto& elem : vec) {
		if (elem.state == State::NEEDS_UPDATE)
		{
			try {
				resolve_file(elem);
				if (elem.success)
					summary.success_update++;

			}
			catch (const std::filesystem::filesystem_error & e){
					summary.failed_files++;
					summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source, elem.dest)), e.what() });
				}
			catch (const std::system_error& e) {
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source, elem.dest)), e.what() });
			}
			
		}
		else if(elem.state == State::NEW_FILE)
		{
			try {
				resolve_file(elem);
				if (elem.success)
					summary.copies++;
			}
			catch (const std::filesystem::filesystem_error& e)
			{
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source, elem.dest)), e.what() });
			}
			catch (const std::system_error& e) {
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source, elem.dest)), e.what() });
			}
		}
		else if (elem.state ==  State::FAILED_READ) {
			summary.failed_files++;
			summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source, elem.dest)) ,elem.error});
		}
		else if (elem.state == State::NEW_DIRECTORY)
		{
			try {
				resolve_file(elem);
				summary.new_directory++;

			}
			catch (const std::exception& e) {
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source,elem.dest)),e.what()});
			}
		}
		else if (elem.state == State::DELETED_DIRECTORY)
		{
			try {
				resolve_file(elem);
				summary.moved_to_deleted++;

			}
			catch (const std::exception& e) {
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source,elem.dest)),e.what() });
			}
		}
		else if (elem.state == State::DELETED_FILE)
		{
			try {
				resolve_file(elem);
				summary.moved_to_deleted++;
			}
			catch (const std::exception& e) {
				summary.failed_files++;
				summary.paths_of_failure.push_back(Atom_for_Summary{ (std::pair(elem.source,elem.dest)),e.what() });
			}
		}
	}
	return summary;

}


