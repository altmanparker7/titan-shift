// List instructions whose text contains any of the given strings, within an address range.
// Usage: -postScript TextUsers.java <from> <to> <text> [text...]
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;

public class TextUsers extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        InstructionIterator it = currentProgram.getListing().getInstructions(toAddr(args[0]), true);
        Address to = toAddr(args[1]);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getAddress().compareTo(to) >= 0) break;
            String text = ins.toString();
            for (int i = 2; i < args.length; i++) {
                if (text.contains(args[i])) {
                    Function f = getFunctionContaining(ins.getAddress());
                    println("USE " + args[i] + " " + ins.getAddress() + " " + (f == null ? "?" : f.getName()) + "  " + text);
                }
            }
        }
    }
}
