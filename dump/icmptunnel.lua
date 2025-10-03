-- icmptunnel.lua
-- Wireshark Lua dissector for ICMP-based file tunnel protocol

local proto_icmptunnel = Proto("icmptunnel", "ICMP FileTunnel")

-- Protocol fields
local f_magic           = ProtoField.uint32("icmptunnel.magic", "Magic", base.HEX)
local f_type            = ProtoField.uint8("icmptunnel.type", "Message Type", base.DEC, { [0]="INIT", [1]="DATA", [2]="FINAL" })
local f_total_chunks    = ProtoField.uint32("icmptunnel.init.total_chunks", "Total Chunks", base.DEC)
local f_total_size      = ProtoField.uint32("icmptunnel.init.total_size", "Total Size", base.DEC)
local f_filename_len    = ProtoField.uint16("icmptunnel.init.filename_len", "Filename Length", base.DEC)
local f_filename        = ProtoField.string("icmptunnel.init.filename", "Filename")
local f_chunk_id        = ProtoField.uint32("icmptunnel.data.chunk_id", "Chunk ID", base.DEC)
local f_file_data       = ProtoField.bytes("icmptunnel.data.file_data", "File Data")
local f_final_sha256    = ProtoField.bytes("icmptunnel.final.sha256", "SHA256 Hash")

proto_icmptunnel.fields = {
    f_magic, f_type,
    f_total_chunks, f_total_size, f_filename_len, f_filename,
    f_chunk_id, f_file_data,
    f_final_sha256
}

-- Magic constant (0x15a90237)
local EXPECTED_MAGIC = 0x15a90237

-- Main dissector function
function proto_icmptunnel.dissector(buffer, pinfo, tree)
    local length = buffer:len()
    if length < 5 then return 0 end

    -- Check magic number
    local magic = buffer(0,4):uint()
    if magic ~= EXPECTED_MAGIC then
        return 0
    end

    -- Set protocol column
    pinfo.cols.protocol = proto_icmptunnel.name

    -- Create protocol tree
    local subtree = tree:add(proto_icmptunnel, buffer(), "ICMP FileTunnel Protocol")

    -- Parse magic and type
    subtree:add(f_magic, buffer(0,4))
    local msg_type = buffer(4,1):uint()
    subtree:add(f_type, buffer(4,1))

    local offset = 5

    if msg_type == 0 then -- INIT
        if length < offset + 10 then 
            pinfo.cols.info = "INIT (incomplete)"
            return length 
        end
        
        local total_chunks = buffer(offset,4):uint()
        subtree:add(f_total_chunks, buffer(offset,4))
        offset = offset + 4
        
        local total_size = buffer(offset,4):uint()
        subtree:add(f_total_size, buffer(offset,4))
        offset = offset + 4
        
        local fname_len = buffer(offset,2):uint()
        subtree:add(f_filename_len, buffer(offset,2))
        offset = offset + 2

        if fname_len > 0 and length >= offset + fname_len then
            local fname = buffer(offset, fname_len):string()
            subtree:add(f_filename, buffer(offset, fname_len))
            pinfo.cols.info = string.format("INIT: %s (%d bytes, %d chunks)", 
                fname, total_size, total_chunks)
            offset = offset + fname_len
        else
            pinfo.cols.info = "INIT (incomplete filename)"
        end

    elseif msg_type == 1 then -- DATA
        if length < offset + 4 then 
            pinfo.cols.info = "DATA (incomplete)"
            return length 
        end
        
        local chunk_id = buffer(offset,4):uint()
        subtree:add(f_chunk_id, buffer(offset,4))
        offset = offset + 4
        
        if length > offset then
            local datalen = length - offset
            subtree:add(f_file_data, buffer(offset, datalen))
            pinfo.cols.info = string.format("DATA: chunk %d (%d bytes)", chunk_id, datalen)
        else
            pinfo.cols.info = string.format("DATA: chunk %d (no data)", chunk_id)
        end

    elseif msg_type == 2 then -- FINAL
        if length >= offset + 32 then
            subtree:add(f_final_sha256, buffer(offset, 32))
            local hash_hex = buffer(offset, 32):bytes():tohex()
            pinfo.cols.info = string.format("FINAL: SHA256 %s...", hash_hex:sub(1, 16))
        else
            pinfo.cols.info = "FINAL (incomplete hash)"
        end

    else
        pinfo.cols.info = string.format("Unknown message type: %d", msg_type)
    end

    return length
end

-- Heuristic function to detect ICMP tunnel protocol
local function heur_dissect_icmptunnel(buffer, pinfo, tree)
    -- For ICMP Echo Request/Reply, the header is 8 bytes (type, code, checksum, id, sequence)
    -- But we need to search for our magic number in the data portion
    
    --print("Heuristic called, buffer length:", buffer:len())
    
    -- Minimum size: ICMP header (8) + magic (4) + type (1) = 13 bytes
    if buffer:len() < 13 then 
        --print("Buffer too short")
        return false 
    end
    
    -- The buffer passed to heuristic dissectors for ICMP contains the full ICMP packet
    -- ICMP header is 8 bytes, data starts after that
    -- However, for Echo Request/Reply, there might be additional data before our protocol
    
    -- Search for magic number in the buffer starting from offset 8 (after ICMP header)
    local start_offset = 0
    local search_end = math.min(buffer:len() - 4, start_offset + 20) -- Search up to 20 bytes
    
    local magic_offset = nil
    for i = start_offset, search_end do
        if buffer:len() >= i + 4 then
            local test_magic = buffer(i, 4):uint()
            --print(string.format("Offset %d: magic = 0x%08x", i, test_magic))
            if test_magic == EXPECTED_MAGIC then
                magic_offset = i
                --print(string.format("Found magic at offset %d!", magic_offset))
                break
            end
        end
    end
    
    if magic_offset == nil then
        --print("Magic not found")
        return false
    end
    
    -- Check if there's enough data for at least magic + type
    local remaining = buffer:len() - magic_offset
    if remaining < 5 then
        --print("Not enough data after magic")
        return false
    end
    
    -- Create a new tvb for just our protocol data
    local payload_tvb = buffer(magic_offset):tvb()
    
    -- Call our dissector
    local bytes_consumed = proto_icmptunnel.dissector(payload_tvb, pinfo, tree)
    
    if bytes_consumed > 0 then
        --print("Dissector succeeded!")
        return true
    end
    
    --print("Dissector returned 0 bytes")
    return false
end

-- Register the heuristic dissector for ICMP
proto_icmptunnel:register_heuristic("icmp", heur_dissect_icmptunnel)
proto_icmptunnel:register_heuristic("icmpv6", heur_dissect_icmptunnel)

-- Also try to register on the data dissector table as a fallback
local data_dis = DissectorTable.get("data")
if data_dis then
    data_dis:add_for_decode_as(proto_icmptunnel)
end
