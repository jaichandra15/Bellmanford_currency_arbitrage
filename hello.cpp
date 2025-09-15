#include<iostream>
#include<fstream>
int main() {
    std::cout << "Hello, World!" << std::endl;
    std::ofstream file("hello.txt");
    file << "Hello, World!" << std::endl;
    file.close();
    return 0;
}