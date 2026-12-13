// List instructions that address memory at a given displacement (e.g. [reg+0x8e0]),
// limited to an address range. Usage: -postScript OffsetUsers.java <from> <to> <disp> [disp...]
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;

public class OffsetUsers extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address from = toAddr(args[0]), to = toAddr(args[1]);
        InstructionIterator it = currentProgram.getListing().getInstructions(from, true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getAddress().compareTo(to) >= 0) break;
            String text = ins.toString();
            for (int i = 2; i < args.length; i++) {
                if (text.contains(" + 0x" + args[i] + "]")) {
                    Function f = getFunctionContaining(ins.getAddress());
                    println("USE " + args[i] + " " + ins.getAddress() + " " + (f == null ? "?" : f.getName()) + "  " + text);
                }
            }
        }
    }
}
