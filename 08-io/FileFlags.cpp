#include <fstream>
#include <iostream>
#include <string>
using namespace std;

int main() {
  // Відкриття файлу для читання
  ifstream file("example_stream.txt");

  if (!file) {
    cerr << "Error opening file for reading." << endl;
    return 1;
  }

  string line;

  // Читання та обробка даних
  while (getline(file, line)) {
    cout << "Read line: " << line << endl;
  }

  // Перевірка причини завершення циклу через прапорці стану:
  if (file.bad()) {
    // bad() - критична помилка I/O (наприклад, відмова носія)
    cerr << "Bad file operation." << endl;
  } else if (file.eof()) {
    // eof() - нормальне досягнення кінця файлу
    cout << "Reached end of file." << endl;
  } else if (file.fail()) {
    // fail() - логічна помилка або помилка формату без досягнення EOF
    cerr << "Fail bit set - possible format error or read error." << endl;
  }

  // Очищення прапорців та закриття файлу
  file.clear();
  file.close();

  // Відкриття файлу для дозапису та демонстрація перевірки стану
  // ios::app - режим додавання (append)
  ofstream outfile("example_stream.txt", ios::app);
  if (!outfile) {
    cerr << "Error opening file for writing." << endl;
    return 1;
  }

  // Операція запису та перевірка стану потоку
  outfile << "Adding new line to file." << endl;
  if (outfile.bad()) {
    cerr << "Bad write operation." << endl;
  } else if (outfile.fail()) {
    cerr << "Fail bit set during write operation." << endl;
  } else if (outfile.good()) {
    cout << "Write operation successful." << endl;
  }

  // Очищення прапорців та закриття файлу
  outfile.clear();
  outfile.close();

  return 0;
}
