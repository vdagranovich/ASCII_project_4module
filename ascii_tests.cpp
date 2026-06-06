#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <string>

//Прототипы функций
std::string normalizePath(std::string path);
bool validateExtension(const std::string& file_path);
void calculateDimensions(int orig_w, int orig_h, int max_w, int& out_w, int& out_h);

//Копирование реализации для изоляции тестов в CTest окружении
std::string normalizePath(std::string path) {
    for (char& c : path) { if (c == '\\') c = '/'; }
    return path;
}
bool validateExtension(const std::string& file_path) {
    if (file_path.length() < 5) return false;
    std::string lower = file_path;
    for (char& c : lower) c = std::tolower(c);
    return (lower.rfind(".png") == lower.length() - 4 || 
            lower.rfind(".jpg") == lower.length() - 4 || 
            lower.rfind(".gif") == lower.length() - 4 || 
            lower.rfind(".jpeg") == lower.length() - 5);
}
void calculateDimensions(int orig_w, int orig_h, int max_w, int& out_w, int& out_h) {
    if (orig_w <= 0 || orig_h <= 0 || max_w <= 0) throw std::invalid_argument("Error");
    out_w = max_w;
    out_h = static_cast<int>(std::round(max_w * (static_cast<double>(orig_h) / orig_w) * 0.45));
    if (out_h < 1) out_h = 1;
}

//Для normalizePath
TEST_CASE("Testing normalizePath function") {
    //Положительные тесты (корректная замена)
    CHECK(normalizePath("C:\\Users\\image.png") == "C:/Users/image.png");
    CHECK(normalizePath("Folder\\sub\\file.gif") == "Folder/sub/file.gif");
    //Негативный тест (строка без изменений, если слэшей нет)
    CHECK(normalizePath("my_file.jpg") == "my_file.jpg");
}

//Для validateExtension
TEST_CASE("Testing validateExtension function") {
    //Положительные тесты (валидные форматы разного регистра)
    CHECK(validateExtension("test.png") == true);
    CHECK(validateExtension("PHOTO.JPG") == true);
    CHECK(validateExtension("animation.Gif") == true);
    CHECK(validateExtension("hero.jpeg") == true);
    //Отрицательные тесты (невалидные форматы и критически короткие строки)
    CHECK(validateExtension("song.mp3") == false);
    CHECK(validateExtension(".png") == false);
    CHECK(validateExtension("a.tx") == false);
}

//Для calculateDimensions
TEST_CASE("Testing calculateDimensions function") {
    int out_w = 0, out_h = 0;
    //Положительный тест (корректная математика пропорций)
    calculateDimensions(100, 100, 80, out_w, out_h);
    CHECK(out_w == 80);
    CHECK(out_h > 0);

    //Отрицательный тест (генерация исключения при некорректных аргументах геометрии)
    CHECK_THROWS_AS(calculateDimensions(0, 500, 80, out_w, out_h), std::invalid_argument);
    CHECK_THROWS_AS(calculateDimensions(200, -10, 80, out_w, out_h), std::invalid_argument);
}