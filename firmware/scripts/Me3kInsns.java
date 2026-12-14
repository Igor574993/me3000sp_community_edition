// Exports every instruction in FLASH as TSV: address, length, bytes, mnemonic, operands, containing function.
// Arg 0: output file.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import java.io.*;

public class Me3kInsns extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        MemoryBlock flash = currentProgram.getMemory().getBlock(toAddr(0x18000L));
        AddressSet set = new AddressSet(flash.getStart(), flash.getEnd());
        FunctionManager fm = currentProgram.getFunctionManager();
        try (PrintWriter w = new PrintWriter(new File(args[0]), "UTF-8")) {
            w.println("addr\tlen\tbytes\tmnemonic\toperands\tfunction");
            for (Instruction ins : currentProgram.getListing().getInstructions(set, true)) {
                StringBuilder hex = new StringBuilder();
                for (byte b : ins.getBytes()) hex.append(String.format("%02X", b));
                String text = ins.toString();
                String mn = ins.getMnemonicString();
                String ops = text.length() > mn.length() ? text.substring(mn.length()).trim() : "";
                Function f = fm.getFunctionContaining(ins.getAddress());
                w.printf("%s\t%d\t%s\t%s\t%s\t%s%n", ins.getAddress(), ins.getLength(), hex, mn, ops,
                    f == null ? "" : f.getName());
            }
        }
    }
}
