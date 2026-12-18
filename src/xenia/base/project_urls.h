/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_BASE_PROJECT_URLS_H_
#define XENIA_BASE_PROJECT_URLS_H_

// Web addresses of the XWK project shown to users (menus, error messages).
// Plain macros so they can be joined with other string literals.

#define XWK_REPOSITORY_URL "https://github.com/danonep2/XWK"
#define XWK_README_URL XWK_REPOSITORY_URL "#readme"
#define XWK_REQUIREMENTS_URL XWK_REPOSITORY_URL "#requirements"
#define XWK_COMPATIBILITY_URL \
  XWK_REPOSITORY_URL "/blob/main/docs/compatibility/README.md"
#define XWK_ISSUES_URL XWK_REPOSITORY_URL "/issues"

#endif  // XENIA_BASE_PROJECT_URLS_H_
