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
