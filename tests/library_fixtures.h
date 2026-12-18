// Library rows built by hand, for tests that need a library of charts without
// any chart files behind it.

#ifndef HYDRA_TESTS_LIBRARY_FIXTURES_H
#define HYDRA_TESTS_LIBRARY_FIXTURES_H

#include <cstdio>
#include <string>

#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"
#include "store/record_store.h"

// The one library row built from names alone. Its chart file does not exist,
// so a click on it lands on FileMissing and starts no job.
inline hydra::store::ChartLibraryEntry library_row(const hydra::store::ChartHash& md5,
                                                   const std::string& title,
                                                   const std::string& artist = "Artist",
                                                   const std::string& charter = "Charter",
                                                   const std::string& album = "Album") {
    hydra::store::ChartLibraryEntry e;
    e.md5 = md5;
    e.title = title;
    e.artist = artist;
    e.charter = charter;
    e.album = album;
    e.notespath = "C:\\charts\\" + md5.text() + "\\notes.chart";
    e.rootfolder = "C:\\charts";
    e.sig = hydra::store::ChartFingerprint::from_text("sig-" + md5.text());
    return e;
}

// The same row for a chart id given as text. The id stands in for a scanned
// chart file's hash, so it is made the way the scan makes one: a digest.
inline hydra::store::ChartLibraryEntry library_row(const std::string& md5,
                                                   const std::string& title,
                                                   const std::string& artist = "Artist",
                                                   const std::string& charter = "Charter",
                                                   const std::string& album = "Album") {
    return library_row(hydra::store::ChartHash::from_digest_hex(md5), title, artist, charter,
                       album);
}

// Library row `i`: md5 "hash<i>" (three digits), title "Song hash<i>", so the
// rows sort by title in the order of `i`.
inline hydra::store::ChartLibraryEntry library_entry(int i) {
    char hash[32];
    std::snprintf(hash, sizeof(hash), "hash%03d", i);
    return library_row(hash, std::string("Song ") + hash);
}

#endif  // HYDRA_TESTS_LIBRARY_FIXTURES_H
