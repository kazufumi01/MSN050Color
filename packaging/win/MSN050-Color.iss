; MSN050 Color — Windows インストーラー（Inno Setup 6）
; GitHub Actions から:  iscc /DMyAppVersion=<ver> packaging\win\MSN050-Color.iss
; AppId は製品ごとに固定。更新で変えない
#define MyAppName "MSN050 Color"
#define BaseName "MSN050-Color"
#define Target "MSN050Color"
#define AppGuid "{{B9360A12-6F13-4E7F-AE39-AB03B95C2FC1}"
#define SupportURL "https://github.com/kazufumi01/MSN050Color/issues"
#include "common.iss"
