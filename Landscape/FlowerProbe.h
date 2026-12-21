// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// FlowerProbe.h
//
// Buffered text output for the per-polygon daily flower resource probe (FLOWER_POLYGON_PROBE_ON).
// A file name ending in ".gz" is written gzip-compressed when ALMaSS is built with zlib
// (ALMASS_USE_ZLIB, as for the .lsb.gz maps); otherwise plain text is written.
// Output only: nothing here is read back by the model.
//

#ifndef FLOWER_PROBE_H
#define FLOWER_PROBE_H

#include <string>
#include <fstream>

/** \brief An append-only text file, gzip-compressed if the name ends in ".gz" and zlib is available.
 *  Text is collected in memory and written in large blocks. Not thread-safe: call from serial code only. */
class FlowerProbeFile {
public:
	explicit FlowerProbeFile(const std::string& a_filename);
	~FlowerProbeFile();
	FlowerProbeFile(const FlowerProbeFile&) = delete;
	FlowerProbeFile& operator=(const FlowerProbeFile&) = delete;
	/** \brief Append text (written when the buffer is full, on Flush() and on closing). */
	void Write(const std::string& a_text);
	/** \brief Write the buffer to the file (keeps the gzip stream open). */
	void Flush();
	/** \brief The name actually written (".gz" is dropped if zlib is not available). */
	const std::string& Name() const { return m_name; }
private:
	std::string m_name;
	std::string m_buffer;
	std::ofstream m_plain;
	void* m_gz = nullptr; ///< gzFile when compressing
};

#endif // FLOWER_PROBE_H
