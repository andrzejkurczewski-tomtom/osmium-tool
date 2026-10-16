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
#include <osmium/osm/object.hpp>

#include <algorithm>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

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
        // NDSENG-9215: a single object (e.g. a way with >10 MiB of tag data)
        // can be larger than the fixed buffer. Grow the fresh buffer to the
        // size of that object instead of failing with "Osmium buffer is full",
        // and report the offending object so the data owner can fix it.
        if (item.padded_size() > buffer_size) {
            const auto& obj = static_cast<const osmium::OSMObject&>(item);
            std::ostringstream msg;
            msg << "osmium extract: oversized object " << osmium::item_type_to_name(obj.type())
                << " " << obj.id() << " (" << item.padded_size() << " bytes > "
                << buffer_size << " byte buffer) in " << m_output_file.filename();
            std::cerr << msg.str() << std::endl;
        }
        m_buffer = osmium::memory::Buffer{std::max(buffer_size, static_cast<std::size_t>(item.padded_size())), osmium::memory::Buffer::auto_grow::no};
    }
    m_buffer.push_back(item);
}

std::string Extract::envelope_as_text() const {
    std::stringstream ss;
    ss << m_envelope;
    return ss.str();
}

