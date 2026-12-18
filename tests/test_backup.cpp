#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include "backup_engine.h"
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <ctime>
namespace fs = std::filesystem;

TEST_CASE("new file is created") {


	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_new_file";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);

	{
		std::ofstream(source_dir / "file1.txt") << "Hello, World!";
	}
	
	REQUIRE(fs::exists(source_dir / "file1.txt"));
	
	std::vector<SourceAndDest> vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE((vec.size() == 1 && vec[0].state == State::NEW_FILE));

	REQUIRE(fs::exists(destination_dir / "file1.txt") == false);

	SummaryWritingFiles summary = copy_files(vec);


	REQUIRE(fs::exists(destination_dir / "file1.txt") == true);
	REQUIRE((summary.copies == 1 && summary.failed_files == 0));
	std::ifstream dest_file(destination_dir / "file1.txt");
	std::ifstream source_file(source_dir / "file1.txt");
	REQUIRE((dest_file.is_open() && source_file.is_open()));

	std::string dest_content, source_content;

	getline(dest_file, dest_content);
	getline(source_file, source_content);

	REQUIRE(dest_content == source_content);

	dest_file.close();
	source_file.close();

	fs::remove_all(temp_dir);
	

}

TEST_CASE("file is updated if changed") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_update_file";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);
	{
		std::ofstream(source_dir / "file1.txt") << "Hello, World!";
		std::ofstream(destination_dir / "file1.txt") << "Old Content";
	}
	REQUIRE(fs::exists(source_dir / "file1.txt"));
	REQUIRE(fs::exists(destination_dir / "file1.txt"));


	std::vector<SourceAndDest> vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});
	REQUIRE((vec.size() == 1 && vec[0].state == State::NEEDS_UPDATE));
	SummaryWritingFiles summary = copy_files(vec);
	REQUIRE_FALSE(fs::exists(destination_dir / "file1.txt.teddytmp"));
	REQUIRE((summary.success_update == 1 && summary.failed_files == 0));
	std::ifstream dest_file(destination_dir / "file1.txt");
	std::ifstream source_file(source_dir / "file1.txt");
	REQUIRE((dest_file.is_open() && source_file.is_open()));
	std::string dest_content, source_content;
	getline(dest_file, dest_content);
	getline(source_file, source_content);
	REQUIRE(dest_content == "Hello, World!");

	vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.empty());



	dest_file.close();
	source_file.close();
	fs::remove_all(temp_dir);
}

TEST_CASE("Empty directory gets created inside backup") {

	fs::remove_all(fs::temp_directory_path() / "teddy_test_empty_dir");

	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_empty_dir";

	fs::create_directories(temp_dir);

	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";

	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);

	fs::path dir_inside_source = source_dir / "empty_dir";

	fs::create_directories(dir_inside_source);

	std::vector<SourceAndDest> vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.size() == 1);

	REQUIRE(vec[0].state == State::NEW_DIRECTORY);

	auto summary = copy_files(vec);

	REQUIRE(summary.new_directory == 1);
	
	fs::path dir_inside_destination = destination_dir / "empty_dir";

	REQUIRE(fs::exists(dir_inside_destination));

	fs::remove_all(temp_dir);
}

TEST_CASE("Mirror backup deletes files that are not inside source") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_backup";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);
	{
		//create 12 files in source and 1 file in destination that should be deleted
		std::ofstream(source_dir / "file1.txt") << "Hello, World!";
		std::ofstream(source_dir / "file3.txt") << "Hello, World!";
		std::ofstream(source_dir / "file4.txt") << "Hello, World!";
		std::ofstream(source_dir / "file5.txt") << "Hello, World!";
		std::ofstream(source_dir / "file6.txt") << "Hello, World!";
		std::ofstream(source_dir / "file7.txt") << "Hello, World!";
		std::ofstream(source_dir / "file8.txt") << "Hello, World!";
		std::ofstream(source_dir / "file9.txt") << "Hello, World!";
		std::ofstream(source_dir / "file10.txt") << "Hello, World!";
		std::ofstream(source_dir / "file11.txt") << "Hello, World!";
		std::ofstream(source_dir / "file12.txt") << "Hello, World!";
		std::ofstream(destination_dir / "file2.txt") << "This file should be deleted.";
	}
	REQUIRE(fs::exists(source_dir / "file1.txt"));
	REQUIRE(fs::exists(source_dir / "file3.txt"));
	REQUIRE(fs::exists(source_dir / "file4.txt"));
	REQUIRE(fs::exists(source_dir / "file5.txt"));
	REQUIRE(fs::exists(source_dir / "file6.txt"));
	REQUIRE(fs::exists(source_dir / "file7.txt"));
	REQUIRE(fs::exists(source_dir / "file8.txt"));
	REQUIRE(fs::exists(source_dir / "file9.txt"));
	REQUIRE(fs::exists(source_dir / "file10.txt"));
	REQUIRE(fs::exists(source_dir / "file11.txt"));
	REQUIRE(fs::exists(source_dir / "file12.txt"));
	REQUIRE(fs::exists(destination_dir / "file2.txt"));

	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; // 
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	std::vector<SourceAndDest> vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.size() == 11);


	SummaryWritingFiles summary = copy_files(vec); // move files to destination so the warning flag isnt raised 


	REQUIRE(summary.failed_files == 0);
	for (std::size_t i = 0;i < vec.size(); ++i) {
		REQUIRE(vec[i].state == State::NEW_FILE);
	}

	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(vec.size() == 1);
	REQUIRE(vec[0].state == State::DELETED_FILE);
	summary = copy_files(vec);
	REQUIRE(summary.failed_files == 0);

	REQUIRE(fs::exists(destination_dir / "file1.txt") == true);
	REQUIRE(fs::exists(destination_dir / "file2.txt") == false);
	REQUIRE( summary.moved_to_deleted == 1);
	std::ostringstream way_to_get_time;
	way_to_get_time << std::put_time(&timeinfo, "%Y-%m-%d_%H-%M-%S");
	std::string time_to_write_in_folder = way_to_get_time.str();
	REQUIRE(fs::exists(destination_dir / "_deleted" / time_to_write_in_folder / "file2.txt") == true);

	fs::remove_all(temp_dir);
}

TEST_CASE("Test safetey limit for mirror backup") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_backup_safety_limit";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);
	{
		//create 12 files in source and 1 file in destination that should be deleted
		std::ofstream(source_dir / "file1.txt") << "Hello, World!";

		std::ofstream(destination_dir / "file2.txt") << "This file should be deleted.";
	}
	REQUIRE(fs::exists(source_dir / "file1.txt"));
	REQUIRE(fs::exists(destination_dir / "file2.txt"));
	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; // 
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	auto vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(!vec.empty());
	REQUIRE(vec.back().state == State::WARNING);

	vec.pop_back(); // remove the warning state to test the copy_files function

	auto summary = copy_files(vec);

	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.moved_to_deleted == 1);

	std::ostringstream way_to_get_time;
	way_to_get_time << std::put_time(&timeinfo, "%Y-%m-%d_%H-%M-%S");
	std::string time_to_write_in_folder = way_to_get_time.str();
	REQUIRE(fs::exists(destination_dir / "_deleted" / time_to_write_in_folder / "file2.txt") == true);


	fs::remove_all(temp_dir);


}

TEST_CASE("Mirror delets a folder that is not inside the source") {

	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_backup_folder";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);

	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";

	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);

	std::string partial_file_name = "file";
	for (std::size_t i = 0;i < 10;i++)
	{
		std::string file_name = partial_file_name + std::to_string(i) + ".txt";
		{
			std::ofstream(source_dir / file_name) << "Hello, World! \n i am the number " << i << "file \n";
		}
	}

	auto vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.size() == 10);

	for (auto i : vec)
		REQUIRE(i.state == State::NEW_FILE);
	
	auto summary = copy_files(vec);

	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.copies == 10);

	fs::create_directories(destination_dir / "folder_missing_from_source");

	std::ofstream(destination_dir / "folder_missing_from_source" / "file.txt") << "Hello, World! \n i am the number 1 file that is not inside the source \n";
	std::ofstream(destination_dir / "folder_missing_from_source" / "file2.txt") << "Hello, World! \n i am the number 2 file that is not inside the source \n";

	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; // 
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(vec.size() == 1);
	REQUIRE(vec[0].state == State::DELETED_DIRECTORY);
	summary = copy_files(vec);
	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.moved_to_deleted == 1);
	std::ostringstream way_to_get_time;
	way_to_get_time << std::put_time(&timeinfo, "%Y-%m-%d_%H-%M-%S");
	std::string time_to_write_in_folder = way_to_get_time.str();
	REQUIRE(!fs::exists(destination_dir / "folder_missing_from_source"));
	REQUIRE(fs::exists(destination_dir / "_deleted" / time_to_write_in_folder / "folder_missing_from_source") == true);

	REQUIRE(fs::exists(destination_dir / "_deleted" / time_to_write_in_folder / "folder_missing_from_source" / "file.txt") == true);
	REQUIRE(fs::exists(destination_dir / "_deleted" / time_to_write_in_folder / "folder_missing_from_source" / "file2.txt") == true);

	fs::remove_all(temp_dir);



}

TEST_CASE("Files with .teddytmp extensions are ignored by mirror") {

	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_backup_ignore_teddytmp"; 
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);

	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";

	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);

	for (size_t i = 0; i < 10; ++i) {
		std::string file_name = "file" + std::to_string(i) + ".txt"; 
		{
			std::ofstream(source_dir / file_name) << "Hello, World! \n i am the number " << i << "file \n";
		}
		REQUIRE(fs::exists(source_dir / file_name));
	}

	auto vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.size() == 10);
	
	auto summary = copy_files(vec);

	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.copies == 10);
	


	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; // 
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	{
		std::ofstream(destination_dir / "tmpFile1.teddytmp") << "This is a temporary file. \n NEED TO BE IGNORED";
		std::ofstream(destination_dir / "tmpFile2.teddytmp") << "This is a temporary file. \n NEED TO BE IGNORED";
		std::ofstream(destination_dir / "NormalFile.txt") << "This is a file that should be deleted. \n";
	}
	REQUIRE(fs::exists(destination_dir / "tmpFile1.teddytmp"));
	REQUIRE(fs::exists(destination_dir / "tmpFile2.teddytmp"));
	REQUIRE(fs::exists(destination_dir / "NormalFile.txt"));

	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(vec.size() == 1); // no files should be deleted since the .teddytmp files are ignored by mirror)
	REQUIRE(vec[0].state == State::DELETED_FILE);
	REQUIRE(vec[0].dest.filename() == "NormalFile.txt");
	
	fs::remove_all(temp_dir);


}

TEST_CASE("Case-only rename does not count as a delted file") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_case_only_rename";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);
	{
		std::ofstream(source_dir / "file1.txt") << "Hello, World!";
		std::ofstream(destination_dir / "file1.txt") << "Hello, World!";
	}
	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; // 
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;
	auto vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);
	REQUIRE(vec.empty()); 

	fs::rename(destination_dir / "file1.txt", destination_dir / "FILE1.txt");
	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);
	REQUIRE(vec.empty()); // should still be empty since the file was only renamed with a case change

	fs::remove_all(temp_dir);
}

TEST_CASE("Files with same sizes but different modification time are considered changed") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_same_size_different_time";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::path destination_dir = temp_dir / "destination";

	fs::create_directories(source_dir);
	fs::create_directories(destination_dir);
	{
		std::ofstream(source_dir / "file1.txt") << "Hello, World!\n same size but different content";
		std::ofstream(destination_dir / "file1.txt") << "Hello, World!\n content different but size same";
	}
	REQUIRE(fs::file_size(source_dir / "file1.txt") == fs::file_size(destination_dir / "file1.txt"));

	fs::last_write_time(destination_dir / "file1.txt", fs::file_time_type::clock::now() - std::chrono::hours(24)); // set the modification time of the destination file to 24 hours ago

	REQUIRE(has_file_been_changed(source_dir / "file1.txt", destination_dir / "file1.txt") == true);

	fs::remove_all(temp_dir);
}

TEST_CASE("Mirror flag rise by reason of size in bytes") {

	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_limit_by_bytes";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);

	fs::path source_dir = temp_dir / "source"; 
	fs::create_directories(source_dir);

	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(destination_dir);

	for (std::size_t i = 0; i < 10; ++i) {
		std::string file_name = "file" + std::to_string(i) + ".txt";
		{
			std::ofstream(source_dir / file_name) << "Hello, World! \n i am the number " << i << "file \n";
		}
		REQUIRE(fs::exists(source_dir / file_name));
	}
	auto vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});

	REQUIRE(vec.size() == 10);
	for (auto i : vec)
		REQUIRE(i.state == State::NEW_FILE);


	auto summary = copy_files(vec);

	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.copies == 10);
	{
		std::ofstream file(destination_dir / "big_file_10kb.txt");
		for (size_t i = 0; i < 10 * 1024;i++) //write 10KB of data to the file
			file << "a";
	}
	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; //
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(vec.size() == 2); // deleted file + warning falg since we're deleting a file that is 99% of the size of the backup folder
	REQUIRE(vec.back().state == State::WARNING);

	fs::remove_all(temp_dir);


}

TEST_CASE("Mirror limit by number of files") {
	fs::path temp_dir = fs::temp_directory_path() / "teddy_test_mirror_limit_by_number_of_files";
	fs::remove_all(temp_dir);
	fs::create_directories(temp_dir);
	fs::path source_dir = temp_dir / "source";
	fs::create_directories(source_dir);
	fs::path destination_dir = temp_dir / "destination";
	fs::create_directories(destination_dir);
	
	{
		std::ofstream file(source_dir / "big_file_in_bytes");
		for (std::size_t i = 0;i < 10 * 1024;i++)
			file << "a";
	}
	auto vec = files_to_be_changed(source_dir, destination_dir, false, std::tm{});
	REQUIRE(vec.size() == 1); // moved the 10 kb file to the backup
	REQUIRE(vec[0].state == State::NEW_FILE);
	auto summary = copy_files(vec);

	REQUIRE(summary.failed_files == 0);
	REQUIRE(summary.copies == 1);

	for (std::size_t i = 0; i < 10; ++i) {
		std::string file_name = "file" + std::to_string(i) + ".txt";
		{
			std::ofstream(destination_dir / file_name) << "Hello, World! \n i am the number " << i << "file \n What a crude fate to be a file\n To be created only for a test\n To be discarded and forgotten\n";
		}
	}
	
	std::tm timeinfo = {};
	timeinfo.tm_year = 2026 - 1900;
	timeinfo.tm_mon = 12 - 1; //
	timeinfo.tm_mday = 18;
	timeinfo.tm_isdst = -1;

	vec = files_to_be_changed(source_dir, destination_dir, true, timeinfo);

	REQUIRE(vec.size() == 11); // the 10 files + warning since there are 1000 files missing from the source
	bool tests_passed = true; //Hopefully

	for(std::size_t i= 0 ; i <10 ;i ++) // we go and check if every file has been classifed as deleted
		if (!vec[i].state == State::DELETED_FILE)
		{
			tests_passed = false;
			break;
		}
	REQUIRE(tests_passed); // all files we're classifed
	// warning , even if the size of the files may be small, they come in a large number(10)
	// since inside the source folder we have only 1 file(size 10kb) we're considering moving 90% of the files
	REQUIRE(vec.back().state == State::WARNING); // so we raise the flag
	fs::remove_all(temp_dir);
}

