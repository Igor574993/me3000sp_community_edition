// Lists the functions that reference each given address, following literal pools:
// target <- (data ref from pool word) <- LDR in a function. Direct code refs are included too.
// Args: output file, then hex addresses.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class Me3kXrefs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        ReferenceManager rm = currentProgram.getReferenceManager();
        Listing listing = currentProgram.getListing();
        try (PrintWriter w = new PrintWriter(new File(args[0]), "UTF-8")) {
            for (int i = 1; i < args.length; i++) {
                Address target = toAddr(Long.parseLong(args[i].replace("0x", ""), 16));
                TreeSet<String> users = new TreeSet<>();
                for (Reference r : rm.getReferencesTo(target)) {
                    Address from = r.getFromAddress();
                    Function f = getFunctionContaining(from);
                    if (f != null && listing.getInstructionAt(from) != null) { users.add(f.getEntryPoint() + " " + f.getName()); continue; }
                    // from is a literal-pool word: find the instructions loading it
                    for (Reference r2 : rm.getReferencesTo(from)) {
                        Function g = getFunctionContaining(r2.getFromAddress());
                        if (g != null) users.add(g.getEntryPoint() + " " + g.getName());
                    }
                }
                w.println(args[i] + "\t" + String.join(" | ", users));
            }
        }
    }
}
