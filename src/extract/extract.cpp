/*

Osmium -- OpenStreetMap data manipulation command line tool
https://osmcode.org/osmium-tool/

Copyright (C) 2013-2023  Jochen Topf <jochen@topf.org>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

*/

#include "extract.hpp"

#include <osmium/io/writer_options.hpp>
#include <osmium/osm/item_type.hpp>

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>

void ObjectCounts::add(const osmium::memory::Item& item) noexcept {
    switch (item.type()) {
        case osmium::item_type::node:
            ++nodes;
            break;
        case osmium::item_type::way:
            ++ways;
            break;
        case osmium::item_type::relation:
            ++relations;
            break;
        default:
            break;
    }
}

std::string ObjectCounts::to_json() const {
    return "{\"nodes\": " + std::to_string(nodes) +
           ", \"ways\": " + std::to_string(ways) +
           ", \"relations\": " + std::to_string(relations) + "}";
}

void Extract::open_file(const osmium::io::Header& header, osmium::io::overwrite output_overwrite, osmium::io::fsync sync, OptionClean const* clean) {
    m_clean = clean;
    m_writer = std::make_unique<osmium::io::Writer>(m_output_file, header, output_overwrite, sync);
}

void Extract::close_file() {
    if (m_writer) {
        if (m_buffer.committed() > 0) {
            m_clean->apply_to(m_buffer);
            (*m_writer)(std::move(m_buffer));
        }
        m_writer->close();
    }
}

void Extract::write(const osmium::memory::Item& item) {
    if (m_buffer.capacity() - m_buffer.committed() < item.padded_size()) {
        m_clean->apply_to(m_buffer);
        (*m_writer)(std::move(m_buffer));
        m_buffer = osmium::memory::Buffer{buffer_size, osmium::memory::Buffer::auto_grow::no};
    }
    m_buffer.push_back(item);
    m_counts.add(item);
}

void Extract::remove_counts_file() const {
    std::remove(counts_filename().c_str()); // a missing file is the normal case
}

void Extract::write_counts_file() const {
    const std::string filename{counts_filename()};
    std::ofstream file{filename, std::ios::binary};
    if (!file.is_open()) {
        throw std::system_error{errno, std::system_category(), "Could not open counts file '" + filename + "'"};
    }
    file << m_counts.to_json() << '\n';
    file.close();
    if (!file) {
        throw std::system_error{errno, std::system_category(), "Could not write counts file '" + filename + "'"};
    }
}

std::string Extract::envelope_as_text() const {
    std::stringstream ss;
    ss << m_envelope;
    return ss.str();
}

