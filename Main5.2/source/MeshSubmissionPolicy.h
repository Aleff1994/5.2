#pragma once
namespace MeshSubmissionPolicy {
// In-game forward/reverse trial on Intel HD 4600: the 512/1536
// client-array boundary beat 256/768 and all-streaming at 38 players.
// In dense crowds the 1024 boundary matched 2048 on the HD 4600.
inline bool PreferClientArraysLimit(bool intel,int vertices,int indices,bool enabled,int limit){
 return enabled && intel && limit>=128 && limit<=8192 && vertices>0 && vertices<=limit && indices>0 && indices<=limit*3;
}
inline bool PreferClientArrays(bool intel, int vertices, int indices, bool enabled = true, bool denseCrowd = false) {
 const int limit = denseCrowd ? 1024 : 512;
 return enabled && intel && vertices > 0 && vertices <= limit && indices > 0 && indices <= limit * 3;
}
}
