// Recovers Thumb-2 TBB/TBH switch tables (armcc pattern: cmp rI,#N ; bcs/bhi default ; tbb [pc,rI]).
// For each table: marks the table bytes as data, disassembles every case target, adds computed-jump
// references and a decompiler jump-table override, then fixes up the containing function body.
// Case targets that Ghidra had turned into separate functions are reported (not deleted).
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.pcode.JumpTable;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.*;
import java.util.*;

public class Me3kFixSwitches extends GhidraScript {

    // Number of cases from the bounds check preceding the TBB/TBH, or -1.
    int caseCount(Instruction tb, String indexReg) {
        Instruction ins = tb;
        String branch = null;
        for (int i = 0; i < 6 && ins != null; i++) {
            ins = getInstructionBefore(ins);
            if (ins == null) break;
            String m = ins.getMnemonicString().toLowerCase();
            if (branch == null && (m.equals("bcs") || m.equals("bhs") || m.equals("bhi") || m.startsWith("bcs.") || m.startsWith("bhi."))) {
                branch = m.startsWith("bhi") ? "bhi" : "bcs";
                continue;
            }
            if (branch != null && m.startsWith("cmp") && ins.getNumOperands() == 2) {
                Object[] r = ins.getOpObjects(0);
                Object[] s = ins.getOpObjects(1);
                if (r.length == 1 && s.length == 1 && s[0] instanceof Scalar && r[0].toString().equalsIgnoreCase(indexReg)) {
                    long n = ((Scalar) s[0]).getUnsignedValue();
                    return (int) (branch.equals("bhi") ? n + 1 : n);
                }
            }
        }
        return -1;
    }

    @Override
    public void run() throws Exception {
        Listing listing = currentProgram.getListing();
        MemoryBlockLike flash = null;
        List<Instruction> tables = new ArrayList<>();
        for (Instruction ins : listing.getInstructions(true)) {
            String m = ins.getMnemonicString().toLowerCase();
            if (m.equals("tbb") || m.equals("tbh")) tables.add(ins);
        }
        int fixed = 0, skipped = 0;
        for (Instruction tb : tables) {
            boolean half = tb.getMnemonicString().equalsIgnoreCase("tbh");
            Object[] ops = tb.getOpObjects(0);
            String idx = ops.length >= 2 ? ops[1].toString() : null;
            int n = idx == null ? -1 : caseCount(tb, idx);
            if (n <= 0 || n > 256) { println("SKIP " + tb.getAddress() + ": no bounds check found"); skipped++; continue; }
            Address tableStart = tb.getAddress().add(4);
            int esize = half ? 2 : 1;
            Address tableEnd = tableStart.add((long) n * esize - 1);
            List<Address> targets = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                int e = half ? (getShort(tableStart.add(2L * i)) & 0xFFFF) : (getByte(tableStart.add(i)) & 0xFF);
                targets.add(tb.getAddress().add(4 + 2L * e));
            }
            // table bytes -> data (clear anything Ghidra mis-disassembled there)
            listing.clearCodeUnits(tableStart, tableEnd, false);
            for (int i = 0; i < n; i++) createData(tableStart.add((long) i * esize), half ? WordDataType.dataType : ByteDataType.dataType);
            Function owner = getFunctionContaining(tb.getAddress());
            ReferenceManager rm = currentProgram.getReferenceManager();
            LinkedHashSet<Address> uniq = new LinkedHashSet<>(targets);
            for (Address t : uniq) {
                Function f = getFunctionAt(t);
                if (f != null && (owner == null || !f.equals(owner)))
                    println("NOTE " + tb.getAddress() + ": case target " + t + " is separate function " + f.getName());
                if (listing.getInstructionAt(t) == null) disassemble(t);
                rm.addMemoryReference(tb.getAddress(), t, RefType.COMPUTED_JUMP, SourceType.USER_DEFINED, 0);
            }
            if (owner != null) {
                new JumpTable(tb.getAddress(), new ArrayList<>(targets), true, 0).writeOverride(owner);
                CreateFunctionCmd.fixupFunctionBody(currentProgram, owner, monitor);
            }
            fixed++;
        }
        println("Me3kFixSwitches: " + fixed + " switch tables recovered, " + skipped + " skipped, of " + tables.size());
    }

    interface MemoryBlockLike {}
}
