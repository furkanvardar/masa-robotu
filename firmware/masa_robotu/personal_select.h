// Masa Robotu - picks the personal content file
// personal.h holds the private content and is kept out of the public repository;
// without it the firmware builds with the placeholders in personal_example.h.
// Define PERSONAL_ROMANTIC_MESSAGES / PERSONAL_SPECIAL_DAYS before including
// this file to get those sections.
#pragma once
#if __has_include("personal.h")
#include "personal.h"
#else
#include "personal_example.h"
#endif
