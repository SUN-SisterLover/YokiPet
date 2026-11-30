file(SHA256 "${EXE}" digest)
file(SIZE "${EXE}" bytes)
file(WRITE "${DESTINATION}" "{\"version\":\"${VERSION}\",\"size\":${bytes},\"sha256\":\"${digest}\"}\n")

