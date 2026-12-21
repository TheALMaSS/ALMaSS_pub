// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// FlowerProbe.cpp
//
// See FlowerProbe.h.
//

#include "FlowerProbe.h"
#include <iostream>
#include <stdexcept>
#ifdef ALMASS_USE_ZLIB
#include <zlib.h>
#endif

namespace {
const size_t kFlushBytes = 4 << 20; // write in blocks of about 4 MB
bool EndsWithGz(const std::string& a) { return a.size() > 3 && a.compare(a.size() - 3, 3, ".gz") == 0; }
}

FlowerProbeFile::FlowerProbeFile(const std::string& a_filename) : m_name(a_filename) {
	m_buffer.reserve(kFlushBytes + (1 << 16));
	if (EndsWithGz(m_name)) {
#ifdef ALMASS_USE_ZLIB
		gzFile gz = gzopen(m_name.c_str(), "wb6");
		if (gz == nullptr) throw std::runtime_error("Cannot open flower probe file " + m_name);
		gzbuffer(gz, 1 << 18);
		m_gz = gz;
		return;
#else
		m_name.resize(m_name.size() - 3);
		std::cerr << "Flower probe: ALMaSS was built without zlib, writing plain text to " << m_name << std::endl;
#endif
	}
	m_plain.open(m_name, std::ios::binary);
	if (!m_plain) throw std::runtime_error("Cannot open flower probe file " + m_name);
}

FlowerProbeFile::~FlowerProbeFile() {
	Flush();
#ifdef ALMASS_USE_ZLIB
	if (m_gz) gzclose(static_cast<gzFile>(m_gz));
#endif
	if (m_plain.is_open()) m_plain.close();
}

void FlowerProbeFile::Write(const std::string& a_text) {
	m_buffer += a_text;
	if (m_buffer.size() >= kFlushBytes) Flush();
}

void FlowerProbeFile::Flush() {
	if (m_buffer.empty()) return;
#ifdef ALMASS_USE_ZLIB
	if (m_gz) {
		if (gzwrite(static_cast<gzFile>(m_gz), m_buffer.data(), static_cast<unsigned>(m_buffer.size())) == 0)
			throw std::runtime_error("Failed writing flower probe file " + m_name);
		m_buffer.clear();
		return;
	}
#endif
	m_plain.write(m_buffer.data(), static_cast<std::streamsize>(m_buffer.size()));
	m_buffer.clear();
}
