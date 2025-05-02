#include <vector>
#include <algorithm>
#include <queue>

#include "moderndbs/external_sort.h"
#include "moderndbs/file.h"


namespace moderndbs {

void external_sort(File& input, size_t num_values, File& output, size_t mem_size) {
    output.resize(input.size());

    using File = moderndbs::File;

    std::vector<uint64_t> values(mem_size / sizeof(uint64_t));
    size_t offset = 0;

    std::vector<std::unique_ptr<File>> temp_files;
    while (offset + mem_size <= num_values * sizeof(uint64_t)) {
        input.read_block(
            offset, 
            mem_size, 
            reinterpret_cast<char*>(values.data())
        );
        std::sort(values.begin(), values.end());
        
        auto temp_file = File::make_temporary_file();
        temp_file->resize(mem_size);
        temp_file->write_block(
            reinterpret_cast<const char*>(values.data()),
            0,
            mem_size
        );
        temp_files.push_back(std::move(temp_file));
        
        offset += mem_size;
    }

    size_t remaining = (num_values * sizeof(uint64_t) - offset) / sizeof(uint64_t);
    
    if (remaining != 0) {
        values.resize(remaining);
        input.read_block(
            offset, 
            remaining * sizeof(uint64_t), 
            reinterpret_cast<char*>(values.data())
        );
        std::sort(values.begin(), values.end());

        auto temp_file = File::make_temporary_file();
        temp_file->resize(remaining * sizeof(uint64_t));
        temp_file->write_block(
            reinterpret_cast<const char*>(values.data()),
            0,
            remaining * sizeof(uint64_t)
        );
        temp_files.push_back(std::move(temp_file));
    }

    std::vector<size_t> runs_index(temp_files.size(), 0);

    // pair -> <value, temp_file_index>
    std::priority_queue<std::pair<uint64_t, size_t>, std::vector<std::pair<uint64_t, size_t>>, std::greater<>> pq;
    for (size_t i = 0; i < temp_files.size(); i++) {
        std::vector<uint64_t> temp_buffer(1);
        temp_files[i]->read_block(0, sizeof(uint64_t), reinterpret_cast<char*>(temp_buffer.data()));
        pq.push({temp_buffer[0], i});
    }

    std::vector<uint64_t> output_values;
    size_t output_offset = 0;
    while (!pq.empty()) {
        auto [ value, file_index ] = pq.top();
        pq.pop();
        output_values.push_back(value);

        if (++runs_index[file_index] < temp_files[file_index]->size() / sizeof(uint64_t)) {
            std::vector<uint64_t> temp_buffer(1);
            temp_files[file_index]->read_block(
                runs_index[file_index] * sizeof(uint64_t), 
                sizeof(uint64_t), 
                reinterpret_cast<char*>(temp_buffer.data())
            );
            pq.push({temp_buffer[0], file_index});
        }

        if (output_values.size() * sizeof(uint64_t) == mem_size) {
            output.write_block(
                reinterpret_cast<const char*>(output_values.data()),
                output_offset * sizeof(uint64_t),
                mem_size
            );
            output_offset += output_values.size();
            output_values.clear();
        }
    }

    if (!output_values.empty()) 
        output.write_block(
            reinterpret_cast<const char*>(output_values.data()),
            output_offset * sizeof(uint64_t),
            output_values.size() * sizeof(uint64_t)
        );
}

}  // namespace moderndbs
