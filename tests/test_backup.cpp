#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include "backup_engine.h"
#include <vector>
#include <string>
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
	timeinfo.tm_mon = 12 - 1; // decembrie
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

