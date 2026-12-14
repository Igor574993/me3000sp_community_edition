// Applies config\symbols.txt to the Ghidra program: renames/creates functions for "code" entries
// and creates primary labels for "data" entries (section keys like "file.c:.data" are skipped).
// Arg 0: path to symbols.txt.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class Me3kApplySymbols extends GhidraScript {
    @Override
    public void run() throws Exception {
        List<String> lines = Files.readAllLines(Paths.get(getScriptArgs()[0]));
        SymbolTable st = currentProgram.getSymbolTable();
        int fn = 0, created = 0, data = 0;
        for (String raw : lines) {
            String l = raw.replaceAll("#.*$", "").trim();
            if (l.isEmpty()) continue;
            String[] p = l.split("\\s+");
            if (p.length < 3 || p[1].contains(":")) continue;
            Address a = toAddr(Long.parseLong(p[0].substring(2), 16));
            if (currentProgram.getMemory().getBlock(a) == null) { println("no memory at " + p[0] + " for " + p[1]); continue; }
            if (p[2].equals("code")) {
                Function f = getFunctionAt(a);
                if (f == null) { disassemble(a); f = createFunction(a, p[1]); created++; }
                if (f != null && !f.getName().equals(p[1])) { f.setName(p[1], SourceType.USER_DEFINED); fn++; }
            } else {
                Symbol s = st.createLabel(a, p[1], SourceType.USER_DEFINED);
                s.setPrimary();
                data++;
            }
        }
        println("Me3kApplySymbols: " + fn + " functions renamed, " + created + " created, " + data + " data labels");
    }
}
