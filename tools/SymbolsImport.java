// Applies a symbols file to the current program: adds the Mega System 1 type A
// memory blocks for main.bin or sound.bin (from MAME's megasys1.cpp maps), then
// labels every address. Kind "vec" also makes a pointer, "code" disassembles and
// creates a function. Adapted from rodland-port's script of the same name.
// Usage: -preScript SymbolsImport.java re/symbols.txt
//@category Rodland

import java.nio.file.Files;
import java.nio.file.Path;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

public class SymbolsImport extends GhidraScript {

    private void block(String name, long start, long size, boolean isVolatile) throws Exception {
        Memory mem = currentProgram.getMemory();
        if (mem.contains(toAddr(start))) {
            return;
        }
        MemoryBlock b = mem.createUninitializedBlock(name, toAddr(start), size, false);
        b.setVolatile(isVolatile);
        b.setWrite(true);
    }

    private void mirror(String name, long start, long of, long size) throws Exception {
        Memory mem = currentProgram.getMemory();
        if (!mem.contains(toAddr(start))) {
            mem.createByteMappedBlock(name, toAddr(start), toAddr(of), size, false).setWrite(true);
        }
    }

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        Path path = Path.of(args.length > 0 ? args[0] : "re/symbols.txt");

        // ponytail: the 20-bit address mask's mirrors (e.g. $FFFF0000 = $F0000) aren't mapped; add mirror() blocks if the code uses them
        if (currentProgram.getName().equals("sound.bin")) {
            block("LATCH_IN", 0x040000, 0x2, true);
            block("LATCH_OUT", 0x060000, 0x2, true);
            block("YM2151", 0x080000, 0x4, true);
            block("OKI1", 0x0A0000, 0x4, true);
            block("OKI2", 0x0C0000, 0x4, true);
            block("RAM", 0x0E0000, 0x10000, false);
            mirror("RAM_MIRROR", 0x0F0000, 0x0E0000, 0x10000); // the reset SSP is $FFFFE
        } else {
            block("IO", 0x080000, 0xA, true);
            block("VREGS", 0x084000, 0x400, true);
            block("PALETTE", 0x088000, 0x800, false);
            block("OBJRAM", 0x08C000, 0x2000, false);
            mirror("OBJRAM_MIRROR", 0x08E000, 0x08C000, 0x2000); // Rod-Land uses this one
            block("SCROLL1", 0x090000, 0x4000, false);
            block("SCROLL2", 0x094000, 0x4000, false);
            block("SCROLL3", 0x098000, 0x4000, false);
            block("RAM", 0x0F0000, 0x10000, false);
        }

        int n = 0;
        for (String line : Files.readAllLines(path)) {
            line = line.strip();
            if (line.isEmpty() || line.startsWith("#")) {
                continue;
            }
            String[] f = line.split("\\s+");
            Address addr = toAddr(Long.parseLong(f[0], 16));
            createLabel(addr, f[1], true, SourceType.USER_DEFINED);
            if (f[2].equals("vec")) {
                createData(addr, PointerDataType.dataType);
            } else if (f[2].equals("code")) {
                disassemble(addr);
                if (getFunctionAt(addr) == null) {
                    createFunction(addr, f[1]);
                }
            }
            n++;
        }
        println("SymbolsImport: applied " + n + " symbols from " + path);
    }
}
