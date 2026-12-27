#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
using Money = long long;
const string FILE_NAME = "trips.txt";
const int LIMIT = 100000;

struct Trip {
    string date, route;
    Money km, rate, price, parking, toll;
};

string rub(Money x) {
    return to_string(x / 100) + "," +
           (x % 100 < 10 ? "0" : "") + to_string(x % 100);
}

// Расходы на топливо за одну поездку в копейках.
Money calculate(const Trip& t) {
    return (t.km * t.rate * t.price + 5000) / 10000;
}

bool dateOK(const string& s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-')
        return false;
    for (int i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (s[i] < '0' || s[i] > '9'))
            return false;
    int y = stoi(s.substr(0, 4)), m = stoi(s.substr(5, 2));
    int d = stoi(s.substr(8, 2));
    using namespace chrono;
    return y >= 2000 && y <= 2099 &&
           year_month_day(year(y), month(m), day(d)).ok();
}

string ask(const string& prompt) {
    string s;
    cout << prompt;
    if (!getline(cin, s)) throw runtime_error("Ввод прерван.");
    return s;
}

// Целые километры или число с точностью до сотых.
Money number(string s, bool fractional, Money low, Money high) {
    if (s.empty() || s.size() > 12) return -1;
    Money x = 0;
    int decimals = -1;
    for (char c : s) {
        if (c >= '0' && c <= '9') {
            x = x * 10 + c - '0';
            if (decimals >= 0) ++decimals;
        } else if (fractional && (c == '.' || c == ',') &&
                   decimals == -1 && c != s.front()) {
            decimals = 0;
        } else return -1;
    }
    if (decimals == 0 || decimals > 2) return -1;
    if (fractional) {
        if (decimals == -1) x *= 100;
        if (decimals == 1) x *= 10;
    }
    return x >= low && x <= high ? x : -1;
}

bool validate(const vector<string>& f, Trip& t) {
    if (f.size() != 7 || !dateOK(f[0]))
        return false;
    const string& route = f[1];
    if (route.size() > 120 || route.find('|') != string::npos ||
        route.find_first_not_of(" \t") == string::npos ||
        route.find_first_of("\r\n\t") != string::npos)
        return false;
    t.date = f[0];
    t.route = route;
    t.km = number(f[2], false, 1, 10000);
    t.rate = number(f[3], true, 1, 10000);
    t.price = number(f[4], true, 1, 100000);
    t.parking = number(f[5], true, 0, 10000000);
    t.toll = number(f[6], true, 0, 10000000);
    return t.km > 0 && t.rate > 0 && t.price > 0 &&
           t.parking >= 0 && t.toll >= 0;
}

vector<Trip> load() {
    vector<Trip> trips;
    if (!filesystem::exists(FILE_NAME)) return trips;
    ifstream in(FILE_NAME);
    if (!in) throw runtime_error("Журнал недоступен.");
    string line;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        istringstream row(line);
        vector<string> fields;
        string field;
        while (getline(row, field, '|')) fields.push_back(field);
        Trip t;
        if (line.empty() || line.back() == '|' || !validate(fields, t))
            throw runtime_error("Ошибка в строке " +
                                to_string(trips.size() + 1));
        if (trips.size() >= LIMIT)
            throw runtime_error("Превышен лимит журнала.");
        trips.push_back(t);
    }
    if (in.bad()) throw runtime_error("Ошибка чтения.");
    return trips;
}

void add(vector<Trip>& trips) {
    if (trips.size() >= LIMIT) {
        cout << "Журнал заполнен.\n";
        return;
    }
    vector<string> fields;
    for (string prompt : {"Дата (ГГГГ-ММ-ДД): ", "Маршрут: ",
         "Пробег, км: ", "Расход, л/100 км: ", "Цена, руб./л: ",
         "Парковка, руб.: ", "Платные дороги, руб.: "})
        fields.push_back(ask(prompt));
    Trip t;
    if (!validate(fields, t)) {
        cout << "Ошибка данных. Поездка не записана.\n";
        return;
    }
    bool separator = false;
    if (!trips.empty()) {
        ifstream old(FILE_NAME, ios::binary);
        old.seekg(-1, ios::end);
        char last;
        if (!old.get(last)) throw runtime_error("Ошибка чтения.");
        separator = last != '\n';
    }
    ofstream out(FILE_NAME, ios::app);
    if (separator) out << '\n';
    out << t.date << '|' << t.route << '|' << t.km << '|'
        << rub(t.rate) << '|' << rub(t.price) << '|'
        << rub(t.parking) << '|' << rub(t.toll) << '\n';
    out.close();
    if (!out) throw runtime_error("Ошибка записи.");
    trips.push_back(t);
    Money gas = calculate(t);
    cout << "Записано. Топливо: " << rub(gas)
         << " руб. Итого: " << rub(gas + t.parking + t.toll)
         << " руб.\n";
}

void report(const vector<Trip>& trips) {
    string month;
    month = ask("Месяц (ГГГГ-ММ): ");
    if (!dateOK(month + "-01")) {
        cout << "Ошибка месяца.\n";
        return;
    }
    Money budget;
    budget = number(ask("Бюджет, руб.: "), true, 0,
                    99999999999LL);
    if (budget < 0) {
        cout << "Ошибка бюджета.\n";
        return;
    }
    Money km = 0, gas = 0, park = 0, road = 0;
    int count = 0;
    for (const Trip& t : trips) {
        if (t.date.substr(0, 7) != month) continue;
        ++count;
        km += t.km;
        Money cost = calculate(t);
        gas += cost;
        park += t.parking;
        road += t.toll;
        cout << t.date << "  " << t.route << "  "
             << rub(cost + t.parking + t.toll) << " руб.\n";
    }
    if (!count) {
        cout << "За этот месяц поездок нет.\n";
        return;
    }
    Money total = gas + park + road;
    cout << "Поездок: " << count << "  Пробег: " << km << " км\n"
         << "Топливо: " << rub(gas) << "  Парковка: " << rub(park)
         << "  Дороги: " << rub(road) << " руб.\n"
         << "Всего: " << rub(total) << " руб.\n"
         << "За 1 км: " << rub((total + km / 2) / km) << " руб.\n";
    if (total > budget)
        cout << "Перерасход: " << rub(total - budget) << " руб.\n";
    else if (total < budget)
        cout << "Остаток: " << rub(budget - total) << " руб.\n";
    else cout << "Бюджет израсходован точно.\n";
}

// Сравнение двух вариантов одной поездки без записи в журнал.
int compareRoutes() {
    Money cost[2];
    for (int i = 0; i < 2; ++i) {
        Trip t;
        cout << "Маршрут " << i + 1 << '\n';
        t.km = number(ask("Пробег, км: "), false, 1, 10000);
        t.rate = number(ask("Расход, л/100 км: "), true, 1, 10000);
        t.price = number(ask("Цена, руб./л: "), true, 1, 100000);
        t.parking = number(ask("Парковка, руб.: "), true, 0, 10000000);
        t.toll = number(ask("Проезд, руб.: "), true, 0, 10000000);
        if (t.km < 0 || t.rate < 0 || t.price < 0 ||
            t.parking < 0 || t.toll < 0) {
            cout << "Ошибка данных маршрута " << i + 1 << ".\n";
            return 1;
        }
        cost[i] = calculate(t) + t.parking + t.toll;
        cout << "Стоимость: " << rub(cost[i]) << " руб.\n";
    }
    if (cost[0] == cost[1]) {
        cout << "Стоимость одинакова. Экономия: 0,00 руб.\n";
    } else {
        int best = cost[0] < cost[1] ? 0 : 1;
        Money saving = cost[1 - best] - cost[best];
        cout << "Выгоднее маршрут " << best + 1 << ".\n"
             << "Экономия: " << rub(saving) << " руб.\n";
    }
    return 0;
}

int main(int argc, char* argv[]) {
    try {
        if (argc == 2 && string(argv[1]) == "compare")
            return compareRoutes();
        if (argc != 1) {
            cerr << "Запуск: ./transport или ./transport compare\n";
            return 1;
        }
        vector<Trip> trips = load();
        cout << "Транспортные расходы. Записей: " << trips.size()
             << "\n1 - добавить поездку   2 - отчёт   0 - выход\n";
        while (true) {
            string cmd;
            cmd = ask("Команда: ");
            if (cmd == "0") break;
            if (cmd == "1") add(trips);
            else if (cmd == "2") report(trips);
            else cout << "Неизвестная команда.\n";
        }
    } catch (const exception& e) {
        cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
