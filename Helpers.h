// Helpers.h - small helper functions used by the whole project
#ifndef HELPERS_H
#define HELPERS_H

#include <iostream>
#include <string>
#include <cctype>
using namespace std;

// "abc-123" and "ABC 123" both become "ABC123"
string normalizePlate(string plate) {
    string result = "";
    for (int i = 0; i < (int)plate.length(); i++) {
        char c = plate[i];
        if (c == ' ' || c == '-')
            continue;
        result += toupper(c);
    }
    return result;
}

// true if text ends with ending (ignores upper/lower case)
bool endsWith(string text, string ending) {
    if (text.length() < ending.length())
        return false;
    int start = text.length() - ending.length();
    for (int i = 0; i < (int)ending.length(); i++) {
        if (tolower(text[start + i]) != tolower(ending[i]))
            return false;
    }
    return true;
}

// 300 -> "300.00"
string money(double amount) {
    int cents = (int)(amount * 100 + 0.5);
    string result = to_string(cents / 100) + ".";
    if (cents % 100 < 10)
        result += "0";
    result += to_string(cents % 100);
    return result;
}

// Business rules (assumed values, change them here)
double permitFee(string zoneType) {
    if (zoneType == "Student") return 300;
    if (zoneType == "Staff") return 600;
    if (zoneType == "Reserved") return 1000;
    return 0;
}

double fineAmount(string violationType) {
    if (violationType == "No valid permit") return 200;
    if (violationType == "Wrong zone") return 100;
    if (violationType == "Expired visitor pass") return 150;
    if (violationType == "Illegal parking") return 250;
    return 0;
}

#endif
