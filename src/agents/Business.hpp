#include <vector>

struct Business {
    int id;
    double capital;
    double revenue;
    double wage;
    double productivity;

    std::vector<int> employees;
};