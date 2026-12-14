// Ghidra post-analysis script: exports function inventory, decompiled C and a coverage summary.
// Arg 0: output directory.
import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import java.io.*;

public class Me3kExport extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args.length > 0 ? args[0] : "out");
        out.mkdirs();

        MemoryBlock flash = currentProgram.getMemory().getBlock(toAddr(0x18000L));
        AddressSet flashSet = new AddressSet(flash.getStart(), flash.getEnd());
        Listing listing = currentProgram.getListing();

        DecompInterface di = new DecompInterface();
        di.setOptions(new DecompileOptions());
        di.toggleCCode(true);
        di.toggleSyntaxTree(false);
        di.openProgram(currentProgram);

        int n = 0, ok = 0;
        long fnBytes = 0;
        try (PrintWriter csv = new PrintWriter(new File(out, "functions.csv"), "UTF-8");
             PrintWriter c = new PrintWriter(new File(out, "decompiled.c"), "UTF-8")) {
            csv.println("entry,name,size,body_min,body_max,decompiled");
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                if (monitor.isCancelled()) break;
                n++;
                long size = f.getBody().getNumAddresses();
                fnBytes += size;
                DecompileResults r = di.decompileFunction(f, 60, monitor);
                boolean good = r != null && r.decompileCompleted() && r.getDecompiledFunction() != null;
                c.println("// ---- 0x" + f.getEntryPoint() + " " + f.getName() + " size=" + size);
                if (good) {
                    ok++;
                    c.println(r.getDecompiledFunction().getC());
                } else {
                    c.println("// DECOMPILE FAILED: " + (r == null ? "null" : r.getErrorMessage()));
                }
                csv.printf("0x%s,%s,%d,0x%s,0x%s,%s%n", f.getEntryPoint(), f.getName(), size,
                    f.getBody().getMinAddress(), f.getBody().getMaxAddress(), good);
            }
        }
        di.dispose();

        long insnBytes = 0;
        for (Instruction ins : listing.getInstructions(flashSet, true)) insnBytes += ins.getLength();
        long dataBytes = 0;
        for (Data d : listing.getDefinedData(flashSet, true)) dataBytes += d.getLength();
        long total = flash.getSize();

        String summary = String.format(
            "image bytes:            %d%n" +
            "functions:              %d (decompiled OK: %d)%n" +
            "bytes in function bodies: %d (%.1f%%)%n" +
            "instruction bytes:      %d (%.1f%%)%n" +
            "defined data bytes:     %d (%.1f%%)%n" +
            "unclassified bytes:     %d (%.1f%%)%n",
            total, n, ok, fnBytes, 100.0 * fnBytes / total,
            insnBytes, 100.0 * insnBytes / total, dataBytes, 100.0 * dataBytes / total,
            total - insnBytes - dataBytes, 100.0 * (total - insnBytes - dataBytes) / total);
        try (PrintWriter s = new PrintWriter(new File(out, "summary.txt"), "UTF-8")) { s.print(summary); }
        println(summary);
    }
}
